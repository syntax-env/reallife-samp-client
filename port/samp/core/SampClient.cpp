#include "SampClient.h"
#include "SampRpcWorld.h"
#include "samp_engine_hooks.h"
#include "../reallife/FireworkSystem.h"
#include "../reallife/FashionFxSystem.h"
#include "../reallife/WeaponSkinSystem.h"
#include "../reallife/CinematicCam.h"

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
#include "Code/Animation/AnimBlendAssociation.h"
#include "Code/Animation/AnimManager.h"
#include "Code/Animation/RpAnimBlend.h"
#include "Code/Audio/AudioEngine.h"
#include "Code/Audio/PC/GameAudioEvents.h"
#include "Code/Collision/ColPoint.h"
#include "Code/Control/gamelogic.h"
#include "Code/Control/stuntjump.h"
#include "Code/Core/Camera.h"
#include "Code/Core/Clock.h"
#include "Code/Core/Game.h"
#include "Code/Core/player.h"
#include "Code/FrontEnd/MobileMenu.h"
#include "Code/Core/Pad.h"
#include "Code/Core/Pools.h"
#include "Code/Core/Stats.h"
#include "Code/Core/Timer.h"
#include "Code/Core/World.h"
#include "Code/Core/fileMgr.h"
#include "Code/Effects/fx.h"
#include "Code/FrontEnd/Radar.h"
#include "Code/FrontEnd/TouchInterface.h"
#include "Code/FrontEnd/Widget.h"
#include "Code/Maths/Quaternion.h"
#include "Code/Objects/Object.h"
#include "Code/Peds/PedIntelligence.h"
#include "Code/Peds/PlayerPed.h"
#include "Code/Renderer/Streaming.h"
#include "Code/Renderer/weather.h"
#include "Code/Renderer/mblur.h"
#include "Code/Task/TaskAttack.h"
#include "Code/Task/TaskCar.h"
#include "Code/Vehicles/Heli.h"
#include "Code/Vehicles/Planes.h"
#include "Code/Vehicles/train.h"
#include "Code/Vehicles/Vehicle.h"
#include "Code/Weapons/WeaponInfo.h"
#include "Code/skeleton/skeleton.h"
#include "OSWrapper/OS_BASE/LIB/LIBInput.h"

#include "pools/SampAnimTable.h"
#include "pools/SampWorldPools.h"
#include "reallife/DiscordRpc.h"
#include "reallife/OmpCefHandshake.h"
#include "reallife/ClientIntegrity.h"
#include "reallife/RealLifeProtocols.h"
#include "reallife/SampVoiceClient.h"
#include "ui/SampOverlay.h"
#include "ui/SampPauseMenu.h"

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
    uint32_t launchTs = 0;
    char launchSig[68] = "";
#if defined(_WIN32)
    uint8_t platformCode = 1;  // Windows
    int fpsLimit = 0;          // 0 = unlocked FPS on PC
#elif defined(__APPLE__)
    uint8_t platformCode = 3;  // iOS
    int fpsLimit = 60;
#else
    uint8_t platformCode = 2;  // Android
    int fpsLimit = 60;
#endif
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

struct SampBulletSyncData {
    uint8_t byteHitType;
    uint16_t wHitID;
    float vecOrigin[3];
    float vecHitPos[3];
    float vecOffsets[3];
    uint8_t byteWeaponID;
};

struct SampSpectatorSyncData {
    uint16_t lrAnalog;
    uint16_t udAnalog;
    uint16_t keys;
    float pos[3];
};
#pragma pack(pop)
static_assert(sizeof(OnFootSyncData) == 68, "ONFOOT_SYNC_DATA must be 68 bytes");
static_assert(sizeof(SampBulletSyncData) == 40, "SampBulletSyncData must be 40 bytes");
static_assert(sizeof(SampSpectatorSyncData) == 18, "SampSpectatorSyncData must be 18 bytes");

ClientConfig g_cfg;
RakClientInterface *g_rakClient = nullptr;
bool g_connected = false;
bool g_inited = false;
bool g_hasSpawnInfo = false;
bool g_spawned = false;
int32_t g_spawnsAvailable = 0;
int32_t g_selectedClassId = 0;
bool g_forceClassSelection = false;
bool g_hasLastMapMarker = false;
float g_lastMapMarkerX = 0.0f;
float g_lastMapMarkerY = 0.0f;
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
uint32_t g_deathMs = 0;
float g_envDmgAccum = 0.0f;
uint16_t g_lastOnFootKeys = 0;
bool g_serverControllable = true;
bool g_cefControlsLocked = false;
uint8_t g_lastWeaponId = 0;
uint32_t g_lastWeaponAmmo = 0;
uint16_t g_lastDamagerId = 0xFFFF;
uint8_t g_lastDamageReason = 255;
uint32_t g_lastDamageMs = 0;
uint8_t g_lastEnvDamageWeapon = 54;
uint32_t g_lastEnvDamageMs = 0;
float g_prevLocalHealth = 100.0f;
float g_prevLocalArmour = 0.0f;
uint16_t g_lastWeaponTargetPlayer = 0xFFFF;
uint16_t g_lastWeaponTargetActor = 0xFFFF;
bool g_cameraTargetEnabled = false;
uint32_t g_lastCameraTargetMs = 0;
uint16_t g_camTargetObj = 0xFFFF;
uint16_t g_camTargetVeh = 0xFFFF;
uint16_t g_camTargetPlayer = 0xFFFF;
uint16_t g_camTargetActor = 0xFFFF;
PlayerSpawnInfo g_spawnInfo;
CVector g_camPos(0.0f, 0.0f, 0.0f);

// Protocol timing, stats, weapons, interior, reconnect state
uint32_t g_onFootSendRateMs = 40;
uint32_t g_inCarSendRateMs = 40;
uint32_t g_firingSendRateMs = 40;
int32_t g_sendMultiplier = 1;
int32_t g_lagCompMode = 0;
uint32_t g_lastSyncSentMs = 0;
uint32_t g_lastAimSentMs = 0;
uint32_t g_lastStatsSentMs = 0;
uint32_t g_lastWeaponsSentMs = 0;
uint32_t g_lastUnoccupiedSentMs = 0;
uint32_t g_lastIntegrityScanMs = 0;
bool g_integrityAlertSent = false;
uint32_t g_integrityDisconnectAtMs = 0;
uint32_t g_lastVehPanels = 0;
uint32_t g_lastVehDoors = 0;
uint8_t g_lastVehLights = 0;
uint8_t g_lastVehTires = 0;
uint16_t g_lastDamageVehId = 0xFFFF;
uint16_t g_lastDestroyedVehId = 0xFFFF;
int32_t g_lastSyncedMoney = 0;
uint32_t g_drunkLevel = 0;
uint32_t g_lastSyncedDrunkLevel = 0;
uint8_t g_lastVisualDrunk = 0;
uint8_t g_lastSyncedInterior = 0;
uint8_t g_lastWeaponSlotType[13] = {};
uint16_t g_lastWeaponSlotAmmo[13] = {};
bool g_needReconnect = false;
uint32_t g_reconnectAtMs = 0;

// Spectator & camera attachment/interpolation state
bool g_isSpectating = false;
uint8_t g_spectateType = 0; // 0=none, 1=player, 2=vehicle
uint16_t g_spectateId = 0xFFFF;
uint8_t g_spectateCamMode = 1;
uint16_t g_camAttachedObjId = 0xFFFF;

struct CamInterpState {
    bool active = false;
    float from[3] = {};
    float to[3] = {};
    uint32_t startMs = 0;
    uint32_t durationMs = 1;
    uint8_t cutType = 2;
};
CamInterpState g_camPosInterp;
CamInterpState g_camLookInterp;

// RPC_InitGame server settings
uint8_t g_localTeam = 255;
bool g_showPlayerTags = true;
float g_nameTagDrawDist = 70.0f;
bool g_nameTagLOS = true;
int32_t g_showPlayerMarkers = 1;
bool g_manualVehicleEngineAndLight = false;
bool g_disableEnterExits = false;
bool g_allowWeapons = true;
bool g_hasServerWeather = false;
Int16 g_serverWeather = 0;
bool g_hasServerTime = false;
uint8_t g_serverHour = 12;
uint8_t g_serverMinute = 0;

static void ApplyServerWeather(uint8_t weather) {
    g_serverWeather = (Int16)weather;
    g_hasServerWeather = true;
    CWeather::ForceWeatherNow(g_serverWeather);
    CWeather::InterpolationValue = 0.0f;
}

static void ApplyServerTime(uint8_t hour, uint8_t minute) {
    g_serverHour = (uint8_t)(hour % 24);
    g_serverMinute = (uint8_t)(minute % 60);
    g_hasServerTime = true;
    CClock::SetGameClock(g_serverHour, g_serverMinute, 0);
}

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
        } else if (strcasecmp(key, "fpslimit") == 0 || strcasecmp(key, "fps_limit") == 0 || strcasecmp(key, "maxfps") == 0) {
            int v = atoi(val);
            if (v <= 0) g_cfg.fpsLimit = 0;
            else if (v < 20) g_cfg.fpsLimit = 20;
            else if (v > 999) g_cfg.fpsLimit = 999;
            else g_cfg.fpsLimit = v;
        }
    }

    const char *envHost = getenv("SAMP_HOST");
    if (envHost && envHost[0]) {
        snprintf(g_cfg.host, sizeof(g_cfg.host), "%s", envHost);
    }
    const char *envPort = getenv("SAMP_PORT");
    if (envPort && envPort[0]) {
        int p = atoi(envPort);
        if (p > 0 && p <= 65535) g_cfg.port = p;
    }
    const char *envName = getenv("SAMP_NAME");
    if (envName && envName[0]) {
        snprintf(g_cfg.name, sizeof(g_cfg.name), "%s", envName);
    }
    const char *envLaunchTs = getenv("RL_LAUNCH_TS");
    if (envLaunchTs && envLaunchTs[0]) {
        g_cfg.launchTs = (uint32_t)strtoul(envLaunchTs, nullptr, 10);
    }
    const char *envLaunchSig = getenv("RL_LAUNCH_SIG");
    if (envLaunchSig && envLaunchSig[0]) {
        snprintf(g_cfg.launchSig, sizeof(g_cfg.launchSig), "%s", envLaunchSig);
    }

    SAMP_LOGI("Loaded SAMP/settings.ini: host=%s port=%d name=%s online=%d fpslimit=%d launcherAuth=%d",
              g_cfg.host, g_cfg.port, g_cfg.name, g_cfg.online ? 1 : 0, g_cfg.fpsLimit,
              (g_cfg.launchTs != 0 && g_cfg.launchSig[0] != '\0') ? 1 : 0);
}

// --- Direct Engine Helpers (zero hooks!) ---

static CPlayerPed *GetLocalPed() {
    return CWorld::Players[0].pPed;
}

static void ApplyPlayerSkin(int32_t skinId) {
    CPlayerPed *ped = GetLocalPed();
    if (!ped || skinId < 0 || skinId > 311) return;
    if (skinId == 74) skinId = 0;  // invalid GTA:SA ped slot
    if (ped->GetModelIndex() == skinId && ped->m_pRwObject) {
        if (SampHook_UseCJWalk()) {
            ped->m_motionAnimGroup = ANIM_PLAYER_PED;
        }
        return;
    }
    if (!CStreaming::HasModelLoaded(skinId)) {
        if (!CStreaming::HasValidStreamEntry(skinId)) {
            SAMP_LOGW("Skin model %d has no valid stream entry, keeping current skin", skinId);
            return;
        }
        CStreaming::RequestModel(skinId, STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }
    if (CStreaming::HasModelLoaded(skinId)) {
        CBaseModelInfo *mi = CModelInfo::GetModelInfo(skinId);
        if (!mi || mi->GetModelType() != 7 || !mi->GetRwObject()) {
            SAMP_LOGW("Skin model %d is not a valid loaded ped model, keeping current skin", skinId);
            return;
        }
        eWeaponType curWpn = ped->GetWeapon() ? ped->GetWeapon()->m_eWeaponType : WEAPONTYPE_UNARMED;
        ped->RemoveWeaponModel(-1);
        ped->DeleteRwObject();
        ped->m_nModelIndex = -1;
        ped->SetModelIndex((uint32)skinId);
        if (SampHook_UseCJWalk()) {
            ped->m_motionAnimGroup = ANIM_PLAYER_PED;
        }
        if (curWpn != WEAPONTYPE_UNARMED) {
            CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo(curWpn, 1);
            if (wi && wi->GetModelId() > 0 && CStreaming::HasModelLoaded(wi->GetModelId())) {
                ped->AddWeaponModel(wi->GetModelId());
            }
        }
        SAMP_LOGI("Applied local player skin=%d", skinId);
    } else {
        SAMP_LOGW("Skin model %d failed to stream", skinId);
    }
}

static void ApplyPlayerPos(float x, float y, float z) {
    CPlayerPed *ped = GetLocalPed();
    if (!ped) return;
    CVector pos(x, y, z);
    const CVector curPos = ped->GetPosition();
    const float dx = pos.x - curPos.x;
    const float dy = pos.y - curPos.y;
    const float dz = pos.z - curPos.z;
    if ((dx * dx + dy * dy + dz * dz) > (80.0f * 80.0f)) {
        CStreaming::LoadScene(pos);
    }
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
            CStreaming::RequestModel(m1, STRFLAG_MISSION_REQUIRED | STRFLAG_PRIORITY_LOAD);
            CStreaming::LoadAllRequestedModels(true);
        }
        if (m2 > 0 && !CStreaming::HasModelLoaded(m2) && CStreaming::HasValidStreamEntry(m2)) {
            CStreaming::RequestModel(m2, STRFLAG_MISSION_REQUIRED | STRFLAG_PRIORITY_LOAD);
            CStreaming::LoadAllRequestedModels(true);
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

static void ResetDefaultWeaponSkills() {
    // SA-MP 0.3.7 defaults all 11 weapon skills to 999 (Hitman / WEAPONSKILL_PRO),
    // which enables WEAPONINFO_MOVEAIM | WEAPONINFO_MOVEFIRE across all platforms
    // so players can strafe/move while aiming and shooting unless the server
    // explicitly lowers a skill via RPC_ScrSetPlayerSkillLevel.
    for (UInt16 i = 0; i <= 10; ++i) {
        CStats::SetStatValue((UInt16)(WEAPONTYPE_PISTOL_SKILL + i), 999.0f);
    }
}

static void PerformLocalSpawn() {
    CPlayerPed *ped = GetLocalPed();
    if (!ped) {
        SAMP_LOGW("PerformLocalSpawn: CWorld::Players[0].pPed is null");
        return;
    }

    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) {
        SampWorldPools::RemovePedFromVehicle(ped);
    }
    if (ped->GetPedState() == PED_DEAD || ped->GetPedState() == PED_DIE || !ped->IsAlive()) {
        ped->SetInitialState(false);
        ped->SetUsesCollision(true);
    }
    ped->m_nPedFlags.bIsDucking = 0;
    ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    CWorld::Players[0].PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
    CGameLogic::GameState = CGameLogic::GAMESTATE_PLAYING;
    SampWorldPools::ClearPlayerAnimations(ped);

    ApplyPlayerSkin(g_spawnInfo.iSkin);
    ApplyPlayerPos(g_spawnInfo.vecPos[0], g_spawnInfo.vecPos[1], g_spawnInfo.vecPos[2] + 0.5f);
    ApplyPlayerHeadingDeg(g_spawnInfo.fRotation);
    ped->m_nHealth = 100.0f;
    ped->m_nArmour = 0.0f;
    g_prevLocalHealth = 100.0f;
    g_prevLocalArmour = 0.0f;
    g_envDmgAccum = 0.0f;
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
    g_isSpectating = false;
    g_forceClassSelection = false;
    SampOverlay::SetClassSelectionActive(false);
    g_spectateType = 0;
    g_spectateId = 0xFFFF;
    g_camAttachedObjId = 0xFFFF;
    g_camPosInterp.active = false;
    g_camLookInterp.active = false;
    g_localTeam = g_spawnInfo.byteTeam;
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
static volatile bool g_pendingPassengerDriveBy = false;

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

static void ToggleLocalPassengerDriveBy() {
    CPlayerPed *ped = GetLocalPed();
    if (!ped || !ped->m_nPedFlags.bInVehicle || !ped->m_pMyVehicle) {
        SAMP_LOGI("Key H: ignored (not in vehicle)");
        return;
    }
    CVehicle *veh = ped->m_pMyVehicle;
    if (veh->pDriver == ped) {
        SAMP_LOGI("Key H: ignored (driver seat uses Q/E + fire)");
        return;
    }

    CPedIntelligence *intel = ped->GetPedIntelligence();
    if (!intel) return;
    CTaskManager *tm = intel->GetTaskManager();
    CTask *prim = tm->GetTask(CTaskManager::TASK_PRIORITY_PRIMARY);
    if (prim && prim->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY) {
        prim->MakeAbortable(ped, CTask::ABORT_PRIORITY_URGENT, nullptr);
        tm->SetTask(nullptr, CTaskManager::TASK_PRIORITY_PRIMARY, false);
        TheCamera.ClearPlayerWeaponMode();
        if (ped->GetPlayerData()) ped->GetPlayerData()->m_bFreeAiming = false;
        if (CPlayerInfo *pi = ped->GetPlayerInfoForThisPlayerPed()) pi->bCanDoDriveBy = true;
        SAMP_LOGI("Key H: exited passenger drive-by");
        return;
    }

    auto isDriveByWeapon = [&](const CWeapon *wp) -> CWeaponInfo * {
        if (!wp || wp->m_eWeaponType < WEAPONTYPE_PISTOL ||
            wp->m_eWeaponType > WEAPONTYPE_SNIPERRIFLE || wp->m_nAmmoTotal <= 0) {
            return nullptr;
        }
        CWeaponInfo *info = CWeaponInfo::GetWeaponInfo(wp->m_eWeaponType, ped->GetWeaponSkill());
        if (!info || info->GetWeaponFireType() != FIRETYPE_INSTANT_HIT) return nullptr;
        return info;
    };

    // GTA:SA often holsters non-SMG guns to Fist (slot 0) when entering a passenger seat.
    // If active weapon isn't a drive-by firearm, auto-select the best firearm with ammo.
    CWeapon *w = ped->GetWeapon();
    CWeaponInfo *wi = isDriveByWeapon(w);
    if (!wi) {
        static const uint8_t kPrioritySlots[5] = {4, 5, 2, 3, 6}; // SMG, Assault, Pistol, Shotgun, Rifle
        for (int i = 0; i < 5; ++i) {
            uint8_t slot = kPrioritySlots[i];
            CWeapon *cand = &ped->m_WeaponSlots[slot];
            if (CWeaponInfo *cwi = isDriveByWeapon(cand)) {
                ped->SetCurrentWeapon(slot);
                w = ped->GetWeapon();
                wi = cwi;
                break;
            }
        }
    }
    if (!w || !wi) {
        SAMP_LOGI("Key H: no instant-hit firearm with ammo in inventory");
        return;
    }
    if (!veh->CanPedLeanOut(ped)) {
        SAMP_LOGI("Key H: vehicle model %d does not allow lean-out", veh->GetModelIndex());
        return;
    }

    if (!ped->m_pWeaponClump && wi->GetModelId() > 0) {
        ped->AddWeaponModel(wi->GetModelId());
    }
    bool seatRHS = (veh->pPassengers[0] == ped || veh->pPassengers[2] == ped);
    auto *task = new CTaskSimpleGangDriveBy(nullptr, nullptr, 100.0f, 100, 8, seatRHS);
    // CTaskSimpleGangDriveBy MUST be placed in TASK_PRIORITY_PRIMARY (same as TaskCar.cpp) so
    // TheCamera switches to MODE_AIMWEAPON_FROMCAR, sitting anims don't overwrite lean-out,
    // and FindTaskActiveByType(TASK_SIMPLE_GANG_DRIVEBY) reports driveBy=1 in PassengerSync.
    tm->SetTask(task, CTaskManager::TASK_PRIORITY_PRIMARY, false);
    SAMP_LOGI("Key H: entered passenger drive-by (wpn=%d ammo=%d rhs=%d)",
              (int)w->m_eWeaponType, w->m_nAmmoTotal, seatRHS ? 1 : 0);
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
    CWeapon *wpn = ped ? ped->GetWeapon() : nullptr;
    uint8_t wpnType = wpn ? (uint8_t)wpn->m_eWeaponType : 0;
    bool isMeleeWpn = (wpnType <= 15);
    // Include GetMeleeAttack() for unarmed/melee weapons (Katana, Knife, Bat, etc.) since
    // CPad::GetWeapon() returns 0 for melee weapons outside targeting mode.
    if (pad->GetWeapon(ped, true) > 0 || (isMeleeWpn && pad->GetMeleeAttack() != 0)) {
        keys |= 4;                                      // KEY_FIRE
    }
    if (pad->GetSprint(0)) keys |= 8;                   // KEY_SPRINT
    // On mobile, avoid calling pad->GetExitVehicle() unconditionally because it passes
    // nFrameCount=1 to CTouchInterface, forcing a ghost car-enter button visible every 40ms.
    {
        CWidget *enterCarW = CTouchInterface::GetWidget(CTouchInterface::WIDGET_ENTER_CAR);
        bool allowExitPoll = (pad->NewState.ButtonTriangle != 0) || (enterCarW && enterCarW->GetEnabled());
        if (allowExitPoll && pad->GetExitVehicle()) keys |= 16; // KEY_SECONDARY_ATTACK
    }
    if (pad->GetJump()) keys |= 32;                     // KEY_JUMP
    // CPad::GetTarget(false) always returns false in GTA:SA Mobile; use TheCamera.IsTargetingActive()
    if (TheCamera.IsTargetingActive() || pad->GetTarget(true)) keys |= 128; // KEY_HANDBRAKE / AIM
    if (pad->GetDuck()) keys |= 2;                      // KEY_CROUCH
    if (pad->GetPedWalk()) keys |= 1024;                // KEY_WALK
    if (pad->GetLookLeft(false)) keys |= 256;           // KEY_LOOK_LEFT
    if (pad->GetLookRight(false)) keys |= 64;           // KEY_LOOK_RIGHT
    if (pad->GetLookBehindForPed()) keys |= (64 | 256); // KEY_LOOK_BEHIND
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
    if (pad->GetCarGunFired(true, false)) keys |= 1;    // KEY_ACTION (secondary vehicle fire)
    if (pad->GetAccelerate() > 0) keys |= 8;            // KEY_SPRINT (accelerate)
    if (pad->GetExitVehicle()) keys |= 16;              // KEY_SECONDARY_ATTACK
    if (pad->GetBrake() > 0) keys |= 32;                // KEY_JUMP (brake/reverse)
    if (pad->GetHandBrake()) keys |= 128;               // KEY_HANDBRAKE
    if (pad->GetHorn(false)) keys |= 2;                 // KEY_CROUCH (horn)
    if (pad->GetLookLeft(false)) keys |= 256;           // KEY_LOOK_LEFT
    if (pad->GetLookRight(false)) keys |= 64;           // KEY_LOOK_RIGHT
    if (pad->GetLookBehindForCar()) keys |= (64 | 256); // KEY_LOOK_BEHIND
    // In vehicles, Spacebar (VK_SPACE -> bit 8 in g_rawHeldKeys) is Handbrake (128), NOT Accelerate (8).
    uint16_t rawInCar = (uint16_t)((g_rawHeldKeys | g_rawLatchedKeys) & ~8u);
    if ((g_rawHeldKeys | g_rawLatchedKeys) & 8u) rawInCar |= 128u;
    keys |= rawInCar;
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
    // NOTE: Do NOT poll pad->ConversationYesJustDown() / ConversationNoJustDown() /
    // GroupControlBackJustDown() here — those single-player Pad helpers pass nFrameCount=1
    // to CTouchInterface, which forces the SP thumbs-up (WIDGET_POSITIVE) and middle-finger/no
    // (WIDGET_NEGATIVE) touch buttons onto the screen every frame. Y/N/H are fed directly via
    // g_pendingExKey from PC keyboard and mobile Quick-Keys.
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
    sync.sirenOn = veh->m_nVehicleFlags.bSirenOrAlarm ? 1 : 0;
    if (veh->GetVehicleType() == VEHICLE_TYPE_PLANE) {
        CPlane *plane = (CPlane *)veh;
        sync.landingGearState = (plane->m_fLGearAngle > 0.5f) ? 1 : 0;
        if (veh->GetModelIndex() == 520) { // Hydra thruster angle packed into 4-byte trainSpeed union
            uint32_t thrustAngle = (uint32_t)(plane->m_fTransformPosition * 5000.0f);
            if (thrustAngle > 5000) thrustAngle = 5000;
            memcpy(&sync.trainSpeed, &thrustAngle, sizeof(uint32_t));
        }
    } else if (veh->GetVehicleType() == VEHICLE_TYPE_TRAIN) {
        sync.trainSpeed = ((CTrain *)veh)->LinearSpeed;
    }

    uint16_t trailerId = 0;
    if (veh->m_pVehicleBeingTowed) {
        uint16_t foundTr = SampWorldPools::FindVehicleId(veh->m_pVehicleBeingTowed);
        if (foundTr != 0xFFFF) trailerId = foundTr;
    }
    sync.trailerId = trailerId;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_VEHICLE_SYNC);
    bs.Write((const char *)&sync, sizeof(SampInCarSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);

    // If towing a synced trailer, send ID_TRAILER_SYNC right after InCarSync
    if (trailerId != 0 && veh->m_pVehicleBeingTowed) {
        CVehicle *tr = veh->m_pVehicleBeingTowed;
        SampTrailerSyncData tsync{};
        tsync.trailerId = trailerId;
        const CVector &tp = tr->GetPosition();
        tsync.pos[0] = tp.x; tsync.pos[1] = tp.y; tsync.pos[2] = tp.z;
        CQuaternion tq;
        RwMatrix trMat;
        tr->GetMatrix().CopyToRwMatrix(&trMat);
        tq.Set(trMat);
        tq.Normalise();
        tsync.quat[0] = tq.w; tsync.quat[1] = -tq.x; tsync.quat[2] = -tq.y; tsync.quat[3] = -tq.z;
        tsync.moveSpeed[0] = tr->m_vecMoveSpeed.x;
        tsync.moveSpeed[1] = tr->m_vecMoveSpeed.y;
        tsync.moveSpeed[2] = tr->m_vecMoveSpeed.z;
        tsync.turnSpeed[0] = tr->m_vecTurnSpeed.x;
        tsync.turnSpeed[1] = tr->m_vecTurnSpeed.y;
        tsync.turnSpeed[2] = tr->m_vecTurnSpeed.z;
        RakNet::BitStream bst;
        bst.Write((uint8_t)ID_TRAILER_SYNC);
        bst.Write((const char *)&tsync, sizeof(SampTrailerSyncData));
        g_rakClient->Send(&bst, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
    }

    // Sync local vehicle damage changes (RPC_DamageVehicle)
    uint32_t panels = 0, doors = 0;
    uint8_t lights = 0, tires = 0;
    SampWorldPools::GetVehicleDamage(veh, panels, doors, lights, tires);
    if (vehId != g_lastDamageVehId) {
        g_lastDamageVehId = vehId;
        g_lastVehPanels = panels;
        g_lastVehDoors = doors;
        g_lastVehLights = lights;
        g_lastVehTires = tires;
    } else if (panels != g_lastVehPanels || doors != g_lastVehDoors ||
               lights != g_lastVehLights || tires != g_lastVehTires) {
        g_lastVehPanels = panels;
        g_lastVehDoors = doors;
        g_lastVehLights = lights;
        g_lastVehTires = tires;
        RakNet::BitStream bsd;
        bsd.Write(vehId);
        bsd.Write(panels);
        bsd.Write(doors);
        bsd.Write(lights);
        bsd.Write(tires);
        g_rakClient->RPC(&RPC_DamageVehicle, &bsd, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
    }

    // Report vehicle destroyed if burned out / drowned
    bool drowned = (veh->m_nPhysicalFlags.bIsInWater && veh->GetVehicleType() != VEHICLE_TYPE_BOAT && veh->m_nHealth < 250.0f);
    if ((veh->m_nHealth <= 0.0f || drowned) && vehId != g_lastDestroyedVehId) {
        g_lastDestroyedVehId = vehId;
        RakNet::BitStream bsx;
        bsx.Write(vehId);
        g_rakClient->RPC(&RPC_VehicleDestroyed, &bsx, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
    }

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
    uint8_t driveBy = (ped->GetPedIntelligence() &&
                       ped->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)) ? 1 : 0;
    // SA-MP 0.3.7 PASSENGER_SYNC_DATA wire bit layout:
    //   seatFlags:     bits 0..5 = seatId (6b), bit 6 = driveBy (1b), bit 7 = cuffed (1b)
    //   currentWeapon: bits 0..5 = weaponId (6b), bits 6..7 = additionalKey (2b)
    sync.seatFlags = (uint8_t)((seatId & 0x3F) | ((driveBy & 0x01) << 6));
    sync.currentWeapon = (uint8_t)((wpnType & 0x3F) | ((exKeys & 0x03) << 6));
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

static void SendSpectatorSync() {
    if (!g_rakClient || !g_connected) return;
    SampSpectatorSyncData spec{};
    if (CPlayerPed *ped = GetLocalPed()) {
        PackOnFootKeys(ped, spec.lrAnalog, spec.udAnalog, spec.keys);
    }
    CVector camPos = TheCamera.GetPosition();
    spec.pos[0] = camPos.x;
    spec.pos[1] = camPos.y;
    spec.pos[2] = camPos.z;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_SPECTATOR_SYNC);
    bs.Write((const char *)&spec, sizeof(SampSpectatorSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
}

static void TickSpectateAndCamera() {
    if (g_isSpectating) {
        CEntity *target = nullptr;
        Int16 camMode = 4; // MODE_FOLLOWPED
        if (g_spectateType == 1 && g_spectateId != 0xFFFF) {
            CPed *p = SampWorldPools::GetRemotePlayerPed(g_spectateId);
            if (p) {
                if (p->m_nPedFlags.bInVehicle && p->m_pMyVehicle) {
                    target = p->m_pMyVehicle;
                    camMode = 18; // MODE_CAM_ON_A_STRING
                } else {
                    target = p;
                    camMode = 4;
                }
            }
        } else if (g_spectateType == 2 && g_spectateId != 0xFFFF) {
            CVehicle *v = SampWorldPools::GetVehicle(g_spectateId);
            if (v) {
                target = v;
                camMode = 18;
            }
        }
        if (target) {
            TheCamera.TakeControl(target, camMode, 2, 1);
            // Keep local ped near spectated entity so GTA streams world & remote entities
            if (CPlayerPed *ped = GetLocalPed()) {
                CVector tp = target->GetPosition();
                ped->SetPosition(CVector(tp.x, tp.y, tp.z + 25.0f));
                ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            }
        }
    } else if (g_camAttachedObjId != 0xFFFF) {
        if (CObject *obj = SampWorldPools::GetObject(g_camAttachedObjId)) {
            const CVector &op = obj->GetPosition();
            const CMatrix &om = obj->GetMatrix();
            TheCamera.SetCamPositionForFixedMode(op, CVector(0.0f, 0.0f, 0.0f));
            TheCamera.TakeControlNoEntity(CVector(op.x + om.xy * 10.0f, op.y + om.yy * 10.0f, op.z + om.zy * 10.0f), 2, 1);
        }
    } else if (g_camPosInterp.active || g_camLookInterp.active) {
        uint32_t now = CTimer::m_snTimeInMillisecondsNonClipped;
        if (g_camPosInterp.active) {
            float t = (float)(now - g_camPosInterp.startMs) / (float)g_camPosInterp.durationMs;
            if (t >= 1.0f) { t = 1.0f; g_camPosInterp.active = false; }
            if (t < 0.0f) t = 0.0f;
            g_camPos = CVector(
                g_camPosInterp.from[0] + (g_camPosInterp.to[0] - g_camPosInterp.from[0]) * t,
                g_camPosInterp.from[1] + (g_camPosInterp.to[1] - g_camPosInterp.from[1]) * t,
                g_camPosInterp.from[2] + (g_camPosInterp.to[2] - g_camPosInterp.from[2]) * t);
            TheCamera.SetCamPositionForFixedMode(g_camPos, CVector(0.0f, 0.0f, 0.0f));
        }
        if (g_camLookInterp.active) {
            float t = (float)(now - g_camLookInterp.startMs) / (float)g_camLookInterp.durationMs;
            if (t >= 1.0f) { t = 1.0f; g_camLookInterp.active = false; }
            if (t < 0.0f) t = 0.0f;
            CVector look(
                g_camLookInterp.from[0] + (g_camLookInterp.to[0] - g_camLookInterp.from[0]) * t,
                g_camLookInterp.from[1] + (g_camLookInterp.to[1] - g_camLookInterp.from[1]) * t,
                g_camLookInterp.from[2] + (g_camLookInterp.to[2] - g_camLookInterp.from[2]) * t);
            TheCamera.TakeControlNoEntity(look, (Int16)g_camLookInterp.cutType, 1);
        }
    }
}

static void SendLocalSync() {
    if (!g_rakClient || !g_connected) return;
    if (g_isSpectating) {
        SendSpectatorSync();
        return;
    }
    if (!g_spawned) return;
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
    g_lastOnFootKeys = sync.wKeys;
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

    // Special action (crouch, jetpack, enter/exit vehicle, or active server special action)
    if (ped->m_nPedFlags.bIsDucking) {
        sync.byteSpecialAction = 1; // SPECIAL_ACTION_DUCK
    } else if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        if (intel->GetTaskJetPack() || intel->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_JETPACK)) {
            sync.byteSpecialAction = 2; // SPECIAL_ACTION_USEJETPACK
        } else {
            // If player dropped their jetpack locally, clear stale cached SPECIAL_ACTION_USEJETPACK
            if (GetLocalSpecialAction() == 2) {
                SetLocalSpecialActionState(0);
            }
            if (intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER) ||
                intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)) {
                sync.byteSpecialAction = 3; // SPECIAL_ACTION_ENTER_VEHICLE
            } else if (intel->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR)) {
                sync.byteSpecialAction = 4; // SPECIAL_ACTION_EXIT_VEHICLE
            } else {
                sync.byteSpecialAction = GetLocalSpecialAction();
            }
        }
    } else {
        sync.byteSpecialAction = GetLocalSpecialAction();
    }

    // Vehicle or object surfing (relative offset in entity local space)
    sync.wSurfInfo = 0;
    if (CEntity *standEnt = ped->m_pEntityStandingOn) {
        uint16_t surfId = 0;
        if (standEnt->GetType() == ENTITY_TYPE_VEHICLE) {
            uint16_t vid = SampWorldPools::FindVehicleId((CVehicle *)standEnt);
            if (vid != 0xFFFF) surfId = vid;
        } else if (standEnt->GetType() == ENTITY_TYPE_OBJECT) {
            uint16_t oid = SampWorldPools::FindObjectId((CObject *)standEnt);
            if (oid != 0xFFFF) surfId = (uint16_t)(SampWorldPools::kMaxVehicles + oid);
        }
        if (surfId >= 1 && surfId < SampWorldPools::kMaxVehicles + SampWorldPools::kMaxObjects) {
            const CMatrix &m = standEnt->GetMatrix();
            const CVector &ep = standEnt->GetPosition();
            float dx = pos.x - ep.x, dy = pos.y - ep.y, dz = pos.z - ep.z;
            float ox = dx * m.xx + dy * m.yx + dz * m.zx;
            float oy = dx * m.xy + dy * m.yy + dz * m.zy;
            float oz = dx * m.xz + dy * m.yz + dz * m.zz;
            if (isfinite(ox) && isfinite(oy) && isfinite(oz) &&
                fabsf(ox) <= 15.0f && fabsf(oy) <= 15.0f && fabsf(oz) <= 15.0f) {
                sync.wSurfInfo = surfId;
                sync.vecSurfOffsets[0] = ox;
                sync.vecSurfOffsets[1] = oy;
                sync.vecSurfOffsets[2] = oz;
            }
        }
    }

    // Current SA-MP 1..1844 animation ID + flags:
    // Send explicit non-PED action/attack/emote animations (e.g. SWORD:sword_1..4, KNIFE:*,
    // BASEBALL:*, FIGHT_B:*, DANCING:*, gun crouchfire/reload, etc.), active scripted
    // CTaskSimpleRunNamedAnim, explicit PED action anims (climb/swim/KO/getup/FightA),
    // and accurate crouch anims (PED:weapon_crouch=1274, guncrouchfwd=1159, guncrouchbwd=1158,
    // crouch_roll_l=1069, crouch_roll_r=1070) when ducking.
    // Never send facial/ambient/fall/turn/stance/duck_cower PED associations so standing players
    // transmit clean PED:idle_stance (1189) and crouching players transmit PED:weapon_crouch (1274).
    if (ped->m_pRwObject) {
        bool hasScriptedNamedAnim =
            (ped->GetPedIntelligence() &&
             ped->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != nullptr);
        bool isDucking = (ped->m_nPedFlags.bIsDucking != 0);

        CAnimBlendAssociation *bestAction = nullptr;
        uint16_t bestActionId = 0;
        float bestActionBlend = -1.0f;

        CAnimBlendAssociation *bestCrouch = nullptr;
        uint16_t bestCrouchId = 0;
        float bestCrouchScore = -1.0f;

        for (CAnimBlendAssociation *assoc = RpAnimBlendClumpGetFirstAssociation((RpClump *)ped->m_pRwObject);
             assoc != nullptr;
             assoc = RpAnimBlendGetNextAssociation(assoc)) {
            if (assoc->IsFlagSet(ABA_FLAG_FACIAL)) continue;
            float blend = assoc->GetBlendAmount();
            float delta = assoc->GetBlendDelta();
            // Capture fast melee swings on frame 1 while blend is still ramping up (delta > 0),
            // but skip animations that are already fading out.
            if (blend <= 0.01f && delta <= 0.0f) continue;
            if (delta < 0.0f && blend < 0.5f) continue;
            CAnimBlendHierarchy *hier = assoc->GetAnimHierarchy();
            if (!hier) continue;
            int32 blkIdx = hier->GetAnimBlock();
            if (blkIdx < 0) continue;
            CAnimBlock *blk = CAnimManager::GetAnimationBlock(blkIdx);
            if (!blk) continue;

            uint16_t sampAnimId = samp::FindSampAnimIdByBlockAndHash(blk->m_name, hier->GetHashKey());
            if (sampAnimId == 0) continue;

            char lib[64] = {}, name[64] = {};
            if (!samp::LookupSampAnimById(sampAnimId, lib, sizeof(lib), name, sizeof(name))) continue;

            float score = blend + (delta > 0.0f ? 0.5f : 0.0f);
            bool isScriptedPartial = hasScriptedNamedAnim && assoc->IsFlagSet(ABA_FLAG_ISPARTIAL);

            bool isIdleOrLoco = false;
            if (isScriptedPartial) {
                // Explicit ApplyPlayerAnimation (including PED:WALK_*, PED:WOMAN_walk*,
                // FAT/MUSCULAR walks, GANGS:prtial_gngtlkA) always sets ABA_FLAG_ISPARTIAL
                // and must be transmitted so GetPlayerAnimationIndex() & remote players see it.
                score += 2.0f;
            } else if (strcasecmp(lib, "PED") == 0) {
                // Track crouch animations separately so weapon/action anims take precedence
                // while crouching still accurately transmits weapon_crouch / guncrouch* / crouch_roll_*.
                bool isCrouchRoll = (strcasecmp(name, "crouch_roll_l") == 0 ||
                                     strcasecmp(name, "crouch_roll_r") == 0);
                bool isCrouchMove = (strcasecmp(name, "guncrouchfwd") == 0 ||
                                     strcasecmp(name, "guncrouchbwd") == 0);
                bool isWeaponCrouch = (strcasecmp(name, "weapon_crouch") == 0);
                if (isDucking && (isCrouchRoll || isCrouchMove || isWeaponCrouch)) {
                    float crouchScore = score + (isCrouchRoll ? 4.0f : (isCrouchMove ? 2.0f : 0.0f));
                    if (crouchScore > bestCrouchScore) {
                        bestCrouch = assoc;
                        bestCrouchId = sampAnimId;
                        bestCrouchScore = crouchScore;
                    }
                    isIdleOrLoco = true;
                } else {
                    bool isExplicitSyncPed = (strncasecmp(name, "climb_", 6) == 0 ||
                                              strncasecmp(name, "swim_", 5) == 0 ||
                                              strncasecmp(name, "KO_", 3) == 0 ||
                                              strncasecmp(name, "getup", 5) == 0 ||
                                              strcasecmp(name, "fall_fall") == 0 ||
                                              strcasecmp(name, "fall_glide") == 0 ||
                                              strcasecmp(name, "fall_skydive") == 0 ||
                                              (wpnType != WEAPONTYPE_KNIFE && strncasecmp(name, "FightA_", 7) == 0));
                    // Only sync PED:* anims when climb/swim/KO/getup/FightA or an explicit scripted
                    // TASK_SIMPLE_NAMED_ANIM is running (never ambient duck_cower/idle/locomotion).
                    if (!isExplicitSyncPed && (!hasScriptedNamedAnim ||
                        strncasecmp(name, "idle", 4) == 0 ||
                        strncasecmp(name, "woman_", 6) == 0 ||
                        strncasecmp(name, "walk_", 5) == 0 ||
                        strncasecmp(name, "run_", 4) == 0 ||
                        strncasecmp(name, "sprint_", 7) == 0 ||
                        strncasecmp(name, "jog_", 4) == 0 ||
                        strncasecmp(name, "jump_", 5) == 0 ||
                        strncasecmp(name, "fall_", 5) == 0 ||
                        strncasecmp(name, "fac", 3) == 0 ||
                        strncasecmp(name, "turn_", 5) == 0 ||
                        strcasecmp(name, "weapon_crouch") == 0 ||
                        strcasecmp(name, "guncrouchfwd") == 0 ||
                        strcasecmp(name, "guncrouchbwd") == 0 ||
                        strcasecmp(name, "crouch_roll_l") == 0 ||
                        strcasecmp(name, "crouch_roll_r") == 0)) {
                        isIdleOrLoco = true;
                    }
                }
            } else if (strcasecmp(lib, "PLAYIDLES") == 0 ||
                       strcasecmp(lib, "FAT") == 0 ||
                       strcasecmp(lib, "MUSCULAR") == 0 ||
                       (wpnType == WEAPONTYPE_KNIFE && strncasecmp(lib, "FIGHT_", 6) == 0) ||
                       strcasecmp(name, "sword_idle") == 0 ||
                       strcasecmp(name, "bat_idle") == 0 ||
                       strcasecmp(name, "fightb_idle") == 0 ||
                       strcasecmp(name, "fightc_idle") == 0 ||
                       strcasecmp(name, "fightd_idle") == 0 ||
                       strcasecmp(name, "fighte_idle") == 0 ||
                       strcasecmp(name, "knife_idle") == 0 ||
                       strcasecmp(name, "knife_part") == 0 ||
                       strcasecmp(name, "weapon_knifeidle") == 0 ||
                       strcasecmp(name, "idle_csaw") == 0 ||
                       strcasecmp(name, "idle_rocket") == 0 ||
                       strcasecmp(name, "walk_start_rocket") == 0 ||
                       strcasecmp(name, "run_rocket") == 0 ||
                       strcasecmp(name, "camstnd_idleloop") == 0 ||
                       strcasecmp(name, "camcrch_idleloop") == 0 ||
                       strcasecmp(name, "fightidle") == 0) {
                isIdleOrLoco = true;
            }

            if (!isIdleOrLoco && score > bestActionBlend) {
                bestAction = assoc;
                bestActionId = sampAnimId;
                bestActionBlend = score;
            }
        }

        CAnimBlendAssociation *chosenAssoc = bestAction ? bestAction : (isDucking ? bestCrouch : nullptr);
        uint16_t chosenId = bestAction ? bestActionId : (isDucking ? bestCrouchId : 0);

        if (chosenAssoc && chosenId != 0) {
            uint16_t animFlags = 0x8004;
            // SA-MP 0.3.7 wire animFlags: low byte = frameDelta (4), high byte bits:
            // 0x0100 = loop, 0x0200 = lockX, 0x0400 = lockY, 0x0800 = freeze, 0x8000 = active.
            if (chosenAssoc->IsFlagSet(ABA_FLAG_ISLOOPED)) animFlags |= 0x0100;
            if (chosenAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTVELOCITY)) animFlags |= 0x0200;
            if (chosenAssoc->IsFlagSet(ABA_FLAG_CANEXTRACTXVELOCITY)) animFlags |= 0x0400;
            if (!chosenAssoc->IsFlagSet(ABA_FLAG_ISFINISHAUTOREMOVE)) animFlags |= 0x0800;
            sync.dwAnimation = (uint32_t)chosenId | ((uint32_t)animFlags << 16);
        } else if (isDucking) {
            // Standard SA-MP 0.3.7 crouching stance (PED:weapon_crouch = 1274, flags = 0x8004)
            sync.dwAnimation = 1274u | (0x8004u << 16);
        } else {
            // Standard SA-MP 0.3.7 standing idle (PED:idle_stance = 1189, flags = 0x8004)
            sync.dwAnimation = 1189u | (0x8004u << 16);
        }
    }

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

static void SendGiveTakeDamage(bool isTake, uint16_t playerId, float amount, uint32_t weaponId, uint32_t bodyPart) {
    if (!g_rakClient || !g_connected || amount <= 0.0f) return;
    RakNet::BitStream bs;
    bs.Write(isTake);
    bs.Write(playerId);
    bs.Write(amount);
    bs.Write(weaponId);
    bs.Write(bodyPart);
    g_rakClient->RPC(&RPC_PlayerGiveTakeDamage, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
}

static float GetWeaponSampDamage(uint8_t weaponId) {
    // Exact GTA:SA IEEE-754 float damage values (intDamage * 0.33f, where 0.33f = 0x3EA8F5C3).
    // Server anti-cheat / weapon-config.inc compares RPC_GiveTakeDamage amounts with exact 32-bit
    // float equality (e.g. 14.0f * 0.33f = 0x4093D70B != 4.62f = 0x4093D70A).
    static constexpr float kScale = 0.33f;
    switch (weaponId) {
        case 0:  return 8.0f * kScale;    // Fist (2.64000010f)
        case 1:  return 8.0f * kScale;    // Brass Knuckles (2.64000010f)
        case 2:  case 3:  case 4:  case 5:  case 6:  case 7:  case 8:
        case 10: case 11: case 12: case 13: case 14: case 15:
            return 14.0f * kScale;        // Golf, Nightstick, Knife, Bat, Shovel, Pool cue, Katana, Cane (4.62000036f)
        case 9:  return 20.0f * kScale;   // Chainsaw (6.60000038f)
        case 22: return 25.0f * kScale;   // 9mm Colt 45 (8.25f)
        case 23: return 40.0f * kScale;   // Silenced 9mm (13.20000076f)
        case 24: return 140.0f * kScale;  // Desert Eagle (46.20000076f)
        case 25: return 10.0f * kScale;   // Pump Shotgun per pellet (3.30000019f)
        case 26: return 10.0f * kScale;   // Sawn-off Shotgun per pellet (3.30000019f)
        case 27: return 15.0f * kScale;   // Combat Shotgun per pellet (4.95000029f)
        case 28: return 20.0f * kScale;   // Micro Uzi (6.60000038f)
        case 29: return 25.0f * kScale;   // MP5 (8.25f)
        case 30: return 30.0f * kScale;   // AK-47 (9.90000057f)
        case 31: return 30.0f * kScale;   // M4 (9.90000057f)
        case 32: return 20.0f * kScale;   // Tec-9 (6.60000038f)
        case 33: return 75.0f * kScale;   // Country Rifle (24.75f)
        case 34: return 125.0f * kScale;  // Sniper Rifle (41.25f)
        case 38: return 140.0f * kScale;  // Minigun (46.20000076f)
        default: break;
    }
    CWeaponInfo *wi = CWeaponInfo::GetWeaponInfo((eWeaponType)weaponId, 1);
    if (wi && wi->m_nDamage > 0) {
        return (float)wi->m_nDamage * kScale;
    }
    return 14.0f * kScale;
}

static uint32_t EstimateBodyPart(float hitZ, float pedZ) {
    float dz = hitZ - pedZ;
    if (dz > 0.55f) return 9;       // HEAD
    if (dz < -0.25f) return 7;      // LEG
    if (dz < -0.05f) return 4;      // GROIN
    return 3;                       // TORSO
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

    uint8_t wState = 0; // WS_NO_BULLETS
    if (CPlayerPed *ped = GetLocalPed()) {
        if (CWeapon *wpn = ped->GetWeapon()) {
            if (wpn->m_eState == WEAPONSTATE_RELOADING) wState = 3; // WS_RELOADING
            else if (wpn->m_nAmmoInClip <= 0) wState = 0;           // WS_NO_BULLETS
            else if (wpn->m_nAmmoInClip == 1) wState = 1;           // WS_LAST_BULLET
            else wState = 2;                                        // WS_MORE_BULLETS
        }
    }
    aim.byteWeaponState = wState;
    // SA-MP 0.3.7 AimSync bAspectRatio encodes (height / width) * 255 (e.g. 16:9 -> ~143)
    float aspect = (RsGlobal.screenWidth > 0) ? ((float)RsGlobal.screenHeight / (float)RsGlobal.screenWidth) : 0.5625f;
    int arByte = (int)(aspect * 255.0f);
    if (arByte < 0) arByte = 0;
    if (arByte > 255) arByte = 255;
    aim.bAspectRatio = (uint8_t)arByte;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_AIM_SYNC);
    bs.Write((const char *)&aim, sizeof(SampAimSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
}

static void OnVehicleTireBurst(void *vehPtr) {
    if (!g_rakClient || !g_connected || !g_spawned || !vehPtr) return;
    CVehicle *veh = static_cast<CVehicle *>(vehPtr);
    uint16_t vehId = SampWorldPools::FindVehicleId(veh);
    if (vehId == 0xFFFF) return;
    uint32_t panels = 0, doors = 0;
    uint8_t lights = 0, tires = 0;
    SampWorldPools::GetVehicleDamage(veh, panels, doors, lights, tires);
    if (vehId == g_lastDamageVehId) {
        g_lastVehPanels = panels;
        g_lastVehDoors = doors;
        g_lastVehLights = lights;
        g_lastVehTires = tires;
    }
    RakNet::BitStream bsd;
    bsd.Write(vehId);
    bsd.Write(panels);
    bsd.Write(doors);
    bsd.Write(lights);
    bsd.Write(tires);
    g_rakClient->RPC(&RPC_DamageVehicle, &bsd, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Synced tire burst vid=%u tires=0x%02X", vehId, tires);
}

static void OnBulletImpact(void *hitEntityPtr, int weaponId,
                           float ox, float oy, float oz,
                           float hx, float hy, float hz) {
    if (!g_rakClient || !g_connected || !g_spawned || g_wasDead) return;
    if (weaponId < 22 || weaponId > 38) return;
    uint8_t wid = (uint8_t)weaponId;

    CEntity *hitEnt = static_cast<CEntity *>(hitEntityPtr);
    SampBulletSyncData bul{};
    bul.byteHitType = 0; // BULLET_HIT_TYPE_NONE
    bul.wHitID = 0xFFFF;
    bul.vecOrigin[0] = ox; bul.vecOrigin[1] = oy; bul.vecOrigin[2] = oz;
    bul.vecHitPos[0] = hx; bul.vecHitPos[1] = hy; bul.vecHitPos[2] = hz;
    bul.vecOffsets[0] = hx; bul.vecOffsets[1] = hy; bul.vecOffsets[2] = hz;
    bul.byteWeaponID = wid;

    if (hitEnt) {
        if (hitEnt->GetType() == ENTITY_TYPE_PED) {
            uint16_t pid = SampWorldPools::FindPlayerId((CPed *)hitEnt);
            if (pid != 0xFFFF) {
                bul.byteHitType = 1; // BULLET_HIT_TYPE_PLAYER
                bul.wHitID = pid;
                CVector ep = hitEnt->GetPosition();
                bul.vecOffsets[0] = hx - ep.x;
                bul.vecOffsets[1] = hy - ep.y;
                bul.vecOffsets[2] = hz - ep.z;
                // Always report GiveDamage to server (RP servers commonly use team=0 for all players).
                float dmg = GetWeaponSampDamage(wid);
                uint32_t bp = EstimateBodyPart(hz, ep.z);
                SendGiveTakeDamage(false, pid, dmg, wid, bp);
                // Visual blood feedback on the hit remote player
                CVector bPos(hx, hy, hz);
                CVector bDir(hx - ox, hy - oy, hz - oz);
                float dLen = bDir.Magnitude();
                if (dLen > 0.01f) bDir *= (0.35f / dLen);
                g_fx.AddBlood(bPos, bDir, 10, ((CPed *)hitEnt)->m_lightingFromCollision);
                SAMP_LOGI("Bullet HIT pid=%u wpn=%u dmg=%.1f bp=%u", pid, wid, dmg, bp);
            } else {
                uint16_t aid = SampWorldPools::FindActorId((CPed *)hitEnt);
                if (aid != 0xFFFF) {
                    CVector ep = hitEnt->GetPosition();
                    RakNet::BitStream bsa;
                    bsa.Write(false);
                    bsa.Write(aid);
                    bsa.Write(GetWeaponSampDamage(wid));
                    bsa.Write((uint32_t)wid);
                    bsa.Write(EstimateBodyPart(hz, ep.z));
                    g_rakClient->RPC(&RPC_GiveDamageActor, &bsa, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                                     UNASSIGNED_NETWORK_ID, nullptr);
                }
            }
        } else if (hitEnt->GetType() == ENTITY_TYPE_VEHICLE) {
            uint16_t vid = SampWorldPools::FindVehicleId((CVehicle *)hitEnt);
            if (vid != 0xFFFF) {
                bul.byteHitType = 2; // BULLET_HIT_TYPE_VEHICLE
                bul.wHitID = vid;
                const CMatrix &m = hitEnt->GetMatrix();
                CVector ep = hitEnt->GetPosition();
                float dx = hx - ep.x, dy = hy - ep.y, dz = hz - ep.z;
                bul.vecOffsets[0] = dx * m.xx + dy * m.yx + dz * m.zx;
                bul.vecOffsets[1] = dx * m.xy + dy * m.yy + dz * m.zy;
                bul.vecOffsets[2] = dx * m.xz + dy * m.yz + dz * m.zz;
            }
        } else if (hitEnt->GetType() == ENTITY_TYPE_OBJECT) {
            uint16_t oid = SampWorldPools::FindObjectId((CObject *)hitEnt);
            if (oid != 0xFFFF) {
                bul.byteHitType = 3; // BULLET_HIT_TYPE_OBJECT
                bul.wHitID = oid;
                const CMatrix &m = hitEnt->GetMatrix();
                CVector ep = hitEnt->GetPosition();
                float dx = hx - ep.x, dy = hy - ep.y, dz = hz - ep.z;
                bul.vecOffsets[0] = dx * m.xx + dy * m.yx + dz * m.zx;
                bul.vecOffsets[1] = dx * m.xy + dy * m.yy + dz * m.zy;
                bul.vecOffsets[2] = dx * m.xz + dy * m.yz + dz * m.zz;
            }
        }
    }

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_BULLET_SYNC);
    bs.Write((const char *)&bul, sizeof(SampBulletSyncData));
    g_rakClient->Send(&bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);

    RealLifeProtocols::AddBulletTracer(ox, oy, oz, hx, hy, hz, 0xFFDD55FF);
}

// FiveM-style 2-hit knife combat + lunge-step + backstab state (cross-platform: PC + Mobile)
static bool g_prevKnifeAttackHeld = false;
static uint32_t g_lastKnifeStabMs = 0;
static uint32_t g_pendingKnifeHitMs = 0;
static uint16_t g_pendingKnifeTargetId = 0xFFFF;
static bool g_pendingKnifeBackstab = false;
static uint8_t g_knifeComboToggle = 0;
static uint32_t g_lastLocalMeleeGiveMs = 0;
static uint32_t g_pendingMeleeApexMs = 0;
static uint8_t g_pendingMeleeWeapon = 0;
static uint32_t g_lastMeleeSwingActionMs = 0;
static uint8_t g_localMeleeHitCombo = 0;

static void OnPedDamage(void *victimPedPtr, void *inflictorEntityPtr,
                        int weaponId, int hitZone, float damageFactor) {
    if (!g_rakClient || !g_connected || !g_spawned || g_wasDead || !victimPedPtr) return;
    CPed *victim = static_cast<CPed *>(victimPedPtr);
    CEntity *inflictor = static_cast<CEntity *>(inflictorEntityPtr);
    CPlayerPed *localPed = GetLocalPed();
    if (!localPed) return;
    uint32_t nowMs = CTimer::m_snTimeInMillisecondsNonClipped;

    // 1. Local player taking damage: record exact environmental/attacker weapon ID
    if (victim == (CPed *)localPed) {
        if (weaponId >= 0 && weaponId <= 54) {
            g_lastEnvDamageWeapon = (uint8_t)weaponId;
            g_lastEnvDamageMs = nowMs;
        }
        if (inflictor && inflictor != (CEntity *)localPed) {
            uint16_t attackerId = 0xFFFF;
            if (inflictor->GetType() == ENTITY_TYPE_PED) {
                attackerId = SampWorldPools::FindPlayerId((CPed *)inflictor);
            } else if (inflictor->GetType() == ENTITY_TYPE_VEHICLE) {
                CVehicle *v = (CVehicle *)inflictor;
                if (v->pDriver) attackerId = SampWorldPools::FindPlayerId(v->pDriver);
            }
            if (attackerId != 0xFFFF) {
                g_lastDamagerId = attackerId;
                g_lastDamageReason = (uint8_t)(weaponId >= 0 && weaponId <= 54 ? weaponId : 54);
                g_lastDamageMs = nowMs;
            }
        }
        return;
    }

    // 2. Local player dealing non-bullet damage (melee, explosions, vehicle ramming) to a remote player
    bool isLocalInflictor = (inflictor == (CEntity *)localPed);
    if (!isLocalInflictor && inflictor && inflictor->GetType() == ENTITY_TYPE_VEHICLE) {
        isLocalInflictor = (((CVehicle *)inflictor)->pDriver == (CPed *)localPed);
    }
    if (!isLocalInflictor) return;

    // Guns are already reported by OnBulletImpact; avoid double-reporting melee/knife within full swing window
    if ((weaponId >= 22 && weaponId <= 34) || weaponId == 38) return;
    if (weaponId == WEAPONTYPE_KNIFE && (nowMs - g_lastKnifeStabMs) < 650) return;
    if (weaponId <= 15 && (nowMs - g_lastLocalMeleeGiveMs) < 650) return;

    uint16_t pid = SampWorldPools::FindPlayerId(victim);
    if (pid == 0xFFFF) return;

    float dmg = (weaponId <= 15) ? GetWeaponSampDamage((uint8_t)weaponId)
                                 : ((damageFactor > 0.0f) ? (damageFactor * 0.33f) : GetWeaponSampDamage((uint8_t)weaponId));
    if (dmg < 1.0f) dmg = GetWeaponSampDamage((uint8_t)weaponId);
    if (dmg > 100.0f) dmg = 100.0f;
    uint32_t bp = (hitZone >= 3 && hitZone <= 9) ? (uint32_t)hitZone : 3;
    if (weaponId <= 15) {
        g_lastLocalMeleeGiveMs = nowMs;
        g_pendingMeleeApexMs = 0;
        g_localMeleeHitCombo = (uint8_t)((g_localMeleeHitCombo + 1) % 3);
        SampOverlay::TriggerHitmarker(g_localMeleeHitCombo == 0);
    }
    SendGiveTakeDamage(false, pid, dmg, (uint32_t)weaponId, bp);
    // Blood feedback on melee hit against remote player
    CVector vp = victim->GetPosition();
    CVector lp = localPed->GetPosition();
    CVector dir(vp.x - lp.x, vp.y - lp.y, 0.15f);
    float dLen = dir.Magnitude();
    if (dLen > 0.01f) dir *= (0.3f / dLen);
    CVector bPos(vp.x, vp.y, vp.z + 0.2f);
    g_fx.AddBlood(bPos, dir, 12, victim->m_lightingFromCollision);
    SAMP_LOGI("Melee/Ped HIT pid=%u wpn=%d dmg=%.1f bp=%u", pid, weaponId, dmg, bp);
}

static void OnRemoteMeleeHitLocal(uint16_t attackerId, uint8_t weaponId) {
    if (!g_rakClient || !g_connected || !g_spawned || g_wasDead) return;
    bool sameTeam = (g_localTeam != 255 && g_localTeam != 0 &&
                     SampWorldPools::GetRemotePlayerTeam(attackerId) == g_localTeam);
    if (sameTeam) return;

    // Record last attacker so lethal SetPlayerHealth(0) attributes the kill to the attacker (not suicide).
    g_lastDamagerId = attackerId;
    g_lastDamageReason = weaponId;
    g_lastDamageMs = CTimer::m_snTimeInMillisecondsNonClipped;

    CPlayerPed *ped = GetLocalPed();
    if (!ped || ped->m_nHealth <= 0.0f || ped->m_nPedFlags.bInVehicle) return;

    float dmg = GetWeaponSampDamage(weaponId);
    SendGiveTakeDamage(true, attackerId, dmg, weaponId, 3);
    // On weapon-config servers (HP offset >= 1000, e.g. 8000000+HP), the server is authoritative
    // via RPC_ScrSetPlayerHealth; only subtract locally on standard SA-MP servers (HP < 1000).
    if (ped->m_nHealth < 1000.0f) {
        if (ped->m_nArmour > 0.0f) {
            float absorbed = (ped->m_nArmour >= dmg) ? dmg : ped->m_nArmour;
            ped->m_nArmour -= absorbed;
            dmg -= absorbed;
        }
        if (dmg > 0.0f) {
            ped->m_nHealth -= dmg;
            if (ped->m_nHealth < 0.0f) ped->m_nHealth = 0.0f;
        }
        g_prevLocalHealth = ped->m_nHealth;
        g_prevLocalArmour = ped->m_nArmour;
    }
    CVector lp = ped->GetPosition();
    CVector bPos(lp.x, lp.y, lp.z + 0.25f);
    CVector bDir(0.0f, 0.0f, 0.15f);
    g_fx.AddBlood(bPos, bDir, 12, ped->m_lightingFromCollision);
    SAMP_LOGI("Took melee hit from pid=%u wpn=%u -> hp=%.1f ar=%.1f",
              attackerId, weaponId, ped->m_nHealth, ped->m_nArmour);
}

static void CheckAndProcessFiveMKnife(uint32_t nowMs) {
    if (!g_rakClient || !g_connected || !g_spawned || g_wasDead) {
        g_prevKnifeAttackHeld = false;
        g_pendingKnifeHitMs = 0;
        g_pendingKnifeTargetId = 0xFFFF;
        g_pendingKnifeBackstab = false;
        return;
    }
    CPlayerPed *ped = GetLocalPed();
    if (!ped || ped->m_nHealth <= 0.0f || ped->m_nPedFlags.bInVehicle || ped->m_nPedFlags.bIsDucking) {
        g_prevKnifeAttackHeld = false;
        g_pendingKnifeHitMs = 0;
        g_pendingKnifeTargetId = 0xFFFF;
        g_pendingKnifeBackstab = false;
        return;
    }
    CWeapon *wpn = ped->GetWeapon();
    if (!wpn || wpn->m_eWeaponType != WEAPONTYPE_KNIFE) {
        g_prevKnifeAttackHeld = false;
        g_pendingKnifeHitMs = 0;
        g_pendingKnifeTargetId = 0xFFFF;
        g_pendingKnifeBackstab = false;
        return;
    }

    // Deliver delayed knife hit only at the blade-thrust apex (~135ms / ~150ms backstab)
    // and only if the lunge actually brought the blade into physical contact range.
    if (g_pendingKnifeHitMs != 0 && nowMs >= g_pendingKnifeHitMs) {
        g_pendingKnifeHitMs = 0;
        uint16_t tid = g_pendingKnifeTargetId;
        bool wasBackstab = g_pendingKnifeBackstab;
        g_pendingKnifeTargetId = 0xFFFF;
        g_pendingKnifeBackstab = false;
        if (tid != 0xFFFF) {
            CVector pos = ped->GetPosition();
            float fwdX = -sinf(ped->m_fCurrentHeading);
            float fwdY = cosf(ped->m_fCurrentHeading);
            CPed *hitPed = nullptr;
            uint16_t confirmedId = SampWorldPools::FindNearestKnifeTarget(
                pos.x, pos.y, pos.z, fwdX, fwdY, wasBackstab ? 1.55f : 1.48f, 0.50f, &hitPed);
            if (confirmedId != 0xFFFF && hitPed) {
                g_lastLocalMeleeGiveMs = nowMs;
                g_localMeleeHitCombo = (uint8_t)((g_localMeleeHitCombo + 1) % 3);
                SampOverlay::TriggerHitmarker(wasBackstab || g_localMeleeHitCombo == 0);
                CVector tpos = hitPed->GetPosition();
                float dx = tpos.x - pos.x;
                float dy = tpos.y - pos.y;
                float d = sqrtf(dx * dx + dy * dy);
                float nx = (d > 0.01f) ? (dx / d) : fwdX;
                float ny = (d > 0.01f) ? (dy / d) : fwdY;
                CVector bloodPos(tpos.x, tpos.y, tpos.z + (wasBackstab ? 0.35f : 0.25f));
                CVector bloodDir(nx * 0.38f, ny * 0.38f, 0.18f);
                g_fx.AddBlood(bloodPos, bloodDir, wasBackstab ? 28 : 18, hitPed->m_lightingFromCollision);
                // bodypart=9 signals a backstab critical to the server (verified server-side by angle)
                SendGiveTakeDamage(false, confirmedId, GetWeaponSampDamage(WEAPONTYPE_KNIFE),
                                   WEAPONTYPE_KNIFE, wasBackstab ? 9 : 3);
            }
        }
    }

    // While in knife stab recovery, suppress GTA's secondary CTaskSimpleFight so it never
    // injects unarmed fightkick/fighta_m animations over the knife.
    if ((nowMs - g_lastKnifeStabMs) < 480) {
        if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
            CTaskManager *tm = intel->GetTaskManager();
            if (CTask *sec = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK)) {
                if (sec->GetTaskType() == CTaskTypes::TASK_SIMPLE_FIGHT) {
                    sec->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
                    tm->SetTaskSecondary(nullptr, CTaskManager::TASK_SECONDARY_ATTACK);
                }
            }
        }
    }

    CPad *pad = CPad::GetPad(0);
    bool attackNow = pad && (pad->MeleeAttackJustDown() != 0 ||
                             pad->GetMeleeAttack() != 0 ||
                             pad->GetWeapon(ped, true) > 0);
    bool justPressed = attackNow && !g_prevKnifeAttackHeld;
    g_prevKnifeAttackHeld = attackNow;
    if (!justPressed) return;

    constexpr uint32_t kKnifeCooldownMs = 420;
    if ((nowMs - g_lastKnifeStabMs) < kKnifeCooldownMs) return;

    // Determine horizontal forward direction from active camera (fallback to ped heading)
    const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    float fwdX = cam.Front.x;
    float fwdY = cam.Front.y;
    float fwdLen = sqrtf(fwdX * fwdX + fwdY * fwdY);
    if (fwdLen > 0.05f) {
        fwdX /= fwdLen;
        fwdY /= fwdLen;
    } else {
        fwdX = -sinf(ped->m_fCurrentHeading);
        fwdY = cosf(ped->m_fCurrentHeading);
    }

    // Search up to 2.35m for FiveM/Thai-RP forward lunge-step into knife contact range
    CVector pos = ped->GetPosition();
    CPed *targetPed = nullptr;
    uint16_t targetId = SampWorldPools::FindNearestKnifeTarget(
        pos.x, pos.y, pos.z, fwdX, fwdY, 2.35f, 0.48f, &targetPed);
    if (targetId == 0xFFFF || !targetPed) return;

    g_lastKnifeStabMs = nowMs;
    g_lastMeleeSwingActionMs = nowMs;
    g_pendingMeleeApexMs = 0;

    CVector tpos = targetPed->GetPosition();
    float dx = tpos.x - pos.x;
    float dy = tpos.y - pos.y;
    float dist = sqrtf(dx * dx + dy * dy);
    float nx = (dist > 0.01f) ? (dx / dist) : fwdX;
    float ny = (dist > 0.01f) ? (dy / dist) : fwdY;

    // Backstab check: attacker is behind the victim (facing same direction as victim's back)
    float vicFwdX = -sinf(targetPed->m_fCurrentHeading);
    float vicFwdY = cosf(targetPed->m_fCurrentHeading);
    float backDot = nx * vicFwdX + ny * vicFwdY;
    bool isBackstab = (backDot >= 0.55f && dist <= 1.75f);

    // Snap smoothly toward target and execute a crisp forward lunge-step into contact range
    float targetHeading = atan2f(-nx, ny);
    ped->SetHeading(targetHeading);
    ped->m_fCurrentHeading = targetHeading;
    ped->m_fDesiredHeading = targetHeading;
    if (dist > 0.72f) {
        // Stronger Thai-RP / FiveM lunge-step velocity scaled to gap (0.24..0.38)
        float lungeSpd = 0.24f + (dist - 0.72f) * 0.11f;
        if (lungeSpd > 0.38f) lungeSpd = 0.38f;
        ped->m_vecMoveSpeed.x = nx * lungeSpd;
        ped->m_vecMoveSpeed.y = ny * lungeSpd;
    }

    // Abort any GTA melee fight task on the secondary slot so it doesn't battle our lunge-stab anim
    if (CPedIntelligence *intel = ped->GetPedIntelligence()) {
        CTaskManager *tm = intel->GetTaskManager();
        if (CTask *sec = tm->GetTaskSecondary(CTaskManager::TASK_SECONDARY_ATTACK)) {
            if (sec->GetTaskType() == CTaskTypes::TASK_SIMPLE_FIGHT) {
                sec->MakeAbortable(ped, CTask::ABORT_PRIORITY_IMMEDIATE, nullptr);
                tm->SetTaskSecondary(nullptr, CTaskManager::TASK_SECONDARY_ATTACK);
            }
        }
    }

    // Backstab uses dramatic thrust (knife_hit_3); normal lunge-step alternates knife_1 / knife_3
    const char *stabAnim = isBackstab ? "knife_hit_3" : ((g_knifeComboToggle++ & 1) ? "knife_1" : "knife_3");
    SampWorldPools::ApplyPlayerAnimation(ped, "KNIFE", stabAnim, 8.0f, false, true, true, false,
                                         isBackstab ? 420 : 340);
    AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_KNIFE, ped);

    // Arm apex contact check so blood & damage fire when the blade actually touches the victim
    g_pendingKnifeHitMs = nowMs + (isBackstab ? 150u : 135u);
    g_pendingKnifeTargetId = targetId;
    g_pendingKnifeBackstab = isBackstab;
}

// Reliable attacker-side melee GiveDamage fallback for all non-knife melee weapons (Fist, Katana,
// Bat, Nightstick, Shovel, etc.) with ~120ms apex hit-frame delay so damage, blood, hitmarker,
// and server stagger align with visual blade/fist contact instead of firing at keypress frame 0.
// Shares g_lastLocalMeleeGiveMs with OnPedDamage so hits are never double-reported.
static void CheckAndProcessLocalMeleeGive(uint32_t nowMs) {
    if (!g_rakClient || !g_connected || !g_spawned || g_wasDead) {
        g_pendingMeleeApexMs = 0;
        return;
    }

    CPlayerPed *ped = GetLocalPed();
    if (!ped || ped->m_nHealth <= 0.0f || ped->m_nPedFlags.bInVehicle ||
        ped->m_nPedFlags.bIsDucking || !ped->m_nPedFlags.bIsStanding) {
        g_pendingMeleeApexMs = 0;
        return;
    }

    CWeapon *wpn = ped->GetWeapon();
    uint8_t wt = wpn ? (uint8_t)wpn->m_eWeaponType : 0;
    if (wt > 15 || wt == WEAPONTYPE_KNIFE) {
        g_pendingMeleeApexMs = 0;
        return;
    }

    CPad *pad = CPad::GetPad(0);
    bool attacking = false;
    if (pad && !pad->DisablePlayerControls) {
        bool heavyCombo = ((g_rawHeldKeys & 16) != 0) &&
                          (TheCamera.IsTargetingActive() || pad->GetTarget(true));
        attacking = (pad->MeleeAttackJustDown() != 0 ||
                     pad->GetMeleeAttack() != 0 ||
                     pad->GetWeapon(ped, true) > 0 ||
                     (g_rawHeldKeys & 4) != 0 ||
                     heavyCombo);
    }

    // Arm weapon-matched apex-frame check when a melee swing starts (and no native hit already fired)
    if (attacking) {
        g_lastMeleeSwingActionMs = nowMs;
        if (g_pendingMeleeApexMs == 0 && (nowMs - g_lastLocalMeleeGiveMs) >= 550) {
            bool longMelee = (wt == 8 || wt == 2 || wt == 5 || wt == 6 || wt == 7 || wt == 9 || wt == 15);
            g_pendingMeleeApexMs = nowMs + (longMelee ? 180u : 145u);
            g_pendingMeleeWeapon = wt;
        }
    }

    if (g_pendingMeleeApexMs == 0 || nowMs < g_pendingMeleeApexMs) return;
    g_pendingMeleeApexMs = 0;

    // If weapon changed mid-swing or GTA's native OnPedDamage already landed, skip fallback
    if (wt != g_pendingMeleeWeapon || (nowMs - g_lastLocalMeleeGiveMs) < 550) return;

    float fwdX = -sinf(ped->m_fCurrentHeading);
    float fwdY = cosf(ped->m_fCurrentHeading);
    float reach = (wt == 8 || wt == 2 || wt == 5 || wt == 6 || wt == 7 || wt == 9 || wt == 15)
                      ? 1.58f
                      : (wt == 3 ? 1.35f : 1.18f);

    CVector pos = ped->GetPosition();
    CPed *targetPed = nullptr;
    uint16_t targetId = SampWorldPools::FindNearestKnifeTarget(
        pos.x, pos.y, pos.z, fwdX, fwdY, reach, 0.55f, &targetPed);
    if (targetId == 0xFFFF || !targetPed) return;

    g_lastLocalMeleeGiveMs = nowMs;
    g_localMeleeHitCombo = (uint8_t)((g_localMeleeHitCombo + 1) % 3);
    SampOverlay::TriggerHitmarker(g_localMeleeHitCombo == 0);
    float dmg = GetWeaponSampDamage(wt);
    SendGiveTakeDamage(false, targetId, dmg, wt, 3);

    CVector tp = targetPed->GetPosition();
    CVector dir(tp.x - pos.x, tp.y - pos.y, 0.15f);
    float dLen = dir.Magnitude();
    if (dLen > 0.01f) dir *= (0.3f / dLen);
    CVector bPos(tp.x, tp.y, tp.z + 0.2f);
    g_fx.AddBlood(bPos, dir, 10, targetPed->m_lightingFromCollision);
    SAMP_LOGI("Melee apex HIT pid=%u wpn=%u dmg=%.1f", targetId, wt, dmg);
}

static void HandleIncomingBulletSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 3 + sizeof(SampBulletSyncData)) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t shooterId = 0;
    SampBulletSyncData bul{};
    if (!bs.Read(pktId) || !bs.Read(shooterId) || !bs.Read((char *)&bul, sizeof(SampBulletSyncData))) return;
    if (!isfinite(bul.vecOrigin[0]) || !isfinite(bul.vecOrigin[1]) || !isfinite(bul.vecOrigin[2]) ||
        !isfinite(bul.vecHitPos[0]) || !isfinite(bul.vecHitPos[1]) || !isfinite(bul.vecHitPos[2])) {
        return;
    }
    RealLifeProtocols::AddBulletTracer(bul.vecOrigin[0], bul.vecOrigin[1], bul.vecOrigin[2],
                                       bul.vecHitPos[0], bul.vecHitPos[1], bul.vecHitPos[2], 0xFF5533FF);

    if (CPed *shooterPed = SampWorldPools::GetRemotePlayerPed(shooterId)) {
        if (bul.byteWeaponID >= 22 && bul.byteWeaponID <= 38) {
            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, (eWeaponType)bul.byteWeaponID, shooterPed);
            SampWorldPools::NotifyRemoteGunShot(shooterId, bul.vecHitPos[0], bul.vecHitPos[1], bul.vecHitPos[2]);
        }
    }

    // If this bullet hit a streamed vehicle (on-foot or drive-by), burst matching tire if hit
    if (bul.byteHitType == 2 && bul.wHitID < SampWorldPools::kMaxVehicles &&
        isfinite(bul.vecOffsets[0]) && isfinite(bul.vecOffsets[1]) && isfinite(bul.vecOffsets[2])) {
        SampWorldPools::TryBurstVehicleTireAtLocalOffset(
            bul.wHitID,
            bul.vecOffsets[0], bul.vecOffsets[1], bul.vecOffsets[2],
            bul.vecHitPos[0], bul.vecHitPos[1], bul.vecHitPos[2]);
    }

    // If this bullet hit the local player, apply damage & notify server via TakeDamage.
    // Note: treat team 0 and 255 as non-team (RP servers commonly pass team=0 in SetSpawnInfo).
    if (bul.byteHitType == 1 && bul.wHitID == g_localPlayerId && g_spawned && !g_wasDead) {
        bool sameTeam = (g_localTeam != 255 && g_localTeam != 0 &&
                         SampWorldPools::GetRemotePlayerTeam(shooterId) == g_localTeam);
        if (!sameTeam) {
            if (CPlayerPed *ped = GetLocalPed()) {
                if (ped->m_nHealth <= 0.0f) return;
                float dmg = GetWeaponSampDamage(bul.byteWeaponID);
                uint32_t bodyPart = EstimateBodyPart(bul.vecHitPos[2], ped->GetPosition().z);
                g_lastDamagerId = shooterId;
                g_lastDamageReason = bul.byteWeaponID;
                g_lastDamageMs = CTimer::m_snTimeInMillisecondsNonClipped;
                SendGiveTakeDamage(true, shooterId, dmg, bul.byteWeaponID, bodyPart);
                // On server-side health systems (weapon-config.inc sets HP to 8000000+HP),
                // let the server authoritatively apply HP/armour via RPC_SetPlayerHealth.
                if (ped->m_nHealth < 1000.0f) {
                    if (ped->m_nArmour > 0.0f) {
                        float absorbed = (ped->m_nArmour >= dmg) ? dmg : ped->m_nArmour;
                        ped->m_nArmour -= absorbed;
                        dmg -= absorbed;
                    }
                    if (dmg > 0.0f) {
                        ped->m_nHealth -= dmg;
                        if (ped->m_nHealth < 0.0f) ped->m_nHealth = 0.0f;
                    }
                    g_prevLocalHealth = ped->m_nHealth;
                    g_prevLocalArmour = ped->m_nArmour;
                }
                CVector hitPos(bul.vecHitPos[0], bul.vecHitPos[1], bul.vecHitPos[2]);
                CVector bDir(bul.vecHitPos[0] - bul.vecOrigin[0], bul.vecHitPos[1] - bul.vecOrigin[1], 0.15f);
                float dLen = bDir.Magnitude();
                if (dLen > 0.01f) bDir *= (0.3f / dLen);
                g_fx.AddBlood(hitPos, bDir, 10, ped->m_lightingFromCollision);
                SAMP_LOGI("Took bullet from pid=%u wpn=%u -> hp=%.1f ar=%.1f",
                          shooterId, bul.byteWeaponID, ped->m_nHealth, ped->m_nArmour);
            }
        }
    }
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
    g_showPlayerTags = bShowPlayerTags;
    g_nameTagDrawDist = (fNameTagDrawDistance > 1.0f && fNameTagDrawDistance < 1000.0f) ? fNameTagDrawDistance : 70.0f;
    g_nameTagLOS = bNameTagLOS;
    g_showPlayerMarkers = iShowPlayerMarkers;
    g_manualVehicleEngineAndLight = bManualVehicleEngineAndLight;
    g_disableEnterExits = bDisableEnterExits;
    g_allowWeapons = bAllowWeapons;
    CStuntJumpManager::SetActive(bStuntBonus);
    SampHook_SetUseCJWalk(bUseCJWalk);
    if (fGravity > 0.0f && fGravity < 0.1f) {
        SampHook_SetGravity(fGravity);
    }
    auto clampRate = [](int32_t r) -> uint32_t {
        if (r < 15) return 15;
        if (r > 250) return 250;
        return (uint32_t)r;
    };
    g_onFootSendRateMs = clampRate(iNetModeNormalOnfootSendRate);
    g_inCarSendRateMs = clampRate(iNetModeNormalIncarSendRate);
    g_firingSendRateMs = clampRate(iNetModeFiringSendRate);
    g_sendMultiplier = (iNetModeSendMultiplier >= 1 && iNetModeSendMultiplier <= 10) ? iNetModeSendMultiplier : 1;
    g_lagCompMode = iLagCompMode;
    strncpy(g_hostName, hostName, sizeof(g_hostName) - 1);
    g_hostName[sizeof(g_hostName) - 1] = '\0';

    ApplyServerTime(byteWorldTime, 0);
    ApplyServerWeather(byteWeather);
    ResetDefaultWeaponSkills();

    SAMP_LOGI("RPC_InitGame: '%s' playerId=%u weather=%u time=%u grav=%.4f rates=(%u,%u,%u) spawns=%d",
              hostName, playerId, byteWeather, byteWorldTime, fGravity,
              g_onFootSendRateMs, g_inCarSendRateMs, g_firingSendRateMs, iSpawnsAvailable);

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
        if (g_forceClassSelection) {
            ApplyPlayerSkin(g_spawnInfo.iSkin);
            SampOverlay::SetClassSelectionActive(true);
        } else {
            RakNet::BitStream bsReqSpawn;
            g_rakClient->RPC(&RPC_RequestSpawn, &bsReqSpawn, HIGH_PRIORITY, RELIABLE, 0, false,
                             UNASSIGNED_NETWORK_ID, nullptr);
            SAMP_LOGI("Sent RPC_RequestSpawn()");
        }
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
    } else if (g_spawnsAvailable > 0) {
        g_forceClassSelection = true;
        SampOverlay::SetClassSelectionActive(true);
    }
}

static void RPC_OnSetSpawnInfo(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    bs.Read((char *)&g_spawnInfo, sizeof(PlayerSpawnInfo));
    g_hasSpawnInfo = true;
    SAMP_LOGI("RPC_ScrSetSpawnInfo: skin=%d team=%u pos=(%.1f, %.1f, %.1f)",
              g_spawnInfo.iSkin, g_spawnInfo.byteTeam, g_spawnInfo.vecPos[0], g_spawnInfo.vecPos[1], g_spawnInfo.vecPos[2]);
}

static void RPC_OnSpawnPlayer(RPCParameters *) {
    SAMP_LOGI("RPC_ScrSpawnPlayer");
    PerformLocalSpawn();
}

static void RPC_OnForceSpawnSelection(RPCParameters *) {
    SAMP_LOGI("RPC_ScrForceSpawnSelection: returning to class selection");
    g_spawned = false;
    g_hasSpawnInfo = false;
    g_forceClassSelection = true;
    SampOverlay::SetClassSelectionActive(true);
    if (g_rakClient) {
        RakNet::BitStream bsReqClass;
        bsReqClass.Write(g_selectedClassId);
        g_rakClient->RPC(&RPC_RequestClass, &bsReqClass, HIGH_PRIORITY, RELIABLE, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
    }
}

static void OnClassSelectAction(int action) {
    if (!g_rakClient || !g_connected) return;
    if (action == 0) {
        RakNet::BitStream bs;
        g_rakClient->RPC(&RPC_RequestSpawn, &bs, HIGH_PRIORITY, RELIABLE, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
        return;
    }
    int maxClasses = (g_spawnsAvailable > 0) ? g_spawnsAvailable : 1;
    g_selectedClassId = (g_selectedClassId + action + maxClasses) % maxClasses;
    RakNet::BitStream bs;
    bs.Write(g_selectedClassId);
    g_rakClient->RPC(&RPC_RequestClass, &bs, HIGH_PRIORITY, RELIABLE, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
}

static void RPC_OnTogglePlayerSpectating(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint32_t spectating = 0;
    bs.Read(spectating);
    SAMP_LOGI("RPC_ScrTogglePlayerSpectating: %u", spectating);
    g_isSpectating = (spectating != 0);
    if (g_isSpectating) {
        g_spectateType = 0;
        g_spectateId = 0xFFFF;
        g_camAttachedObjId = 0xFFFF;
    } else {
        g_spectateType = 0;
        g_spectateId = 0xFFFF;
        TheCamera.RestoreWithJumpCut();
        if (g_hasSpawnInfo) {
            PerformLocalSpawn();
        }
    }
}

static void RPC_OnPlayerSpectatePlayer(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t playerId = 0xFFFF;
    uint8_t camType = 1;
    bs.Read(playerId);
    bs.Read(camType);
    g_isSpectating = true;
    g_spectateType = 1;
    g_spectateId = playerId;
    g_spectateCamMode = camType;
    SAMP_LOGI("RPC_ScrPlayerSpectatePlayer: pid=%u mode=%u", playerId, camType);
}

static void RPC_OnPlayerSpectateVehicle(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t vehId = 0xFFFF;
    uint8_t camType = 1;
    bs.Read(vehId);
    bs.Read(camType);
    g_isSpectating = true;
    g_spectateType = 2;
    g_spectateId = vehId;
    g_spectateCamMode = camType;
    SAMP_LOGI("RPC_ScrPlayerSpectateVehicle: vid=%u mode=%u", vehId, camType);
}

static void RPC_OnAttachCameraToObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint16_t objId = 0xFFFF;
    bs.Read(objId);
    g_camAttachedObjId = objId;
    SAMP_LOGI("RPC_ScrAttachCameraToObject: objId=%u", objId);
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

static void RPC_OnSetPlayerPosFindZ(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float x = 0, y = 0, z = 0;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    CStreaming::LoadScene(CVector(x, y, z));
    bool found = false;
    float gz = CWorld::FindGroundZFor3DCoord(x, y, z + 5.0f, &found, nullptr);
    if (!found) {
        gz = CWorld::FindGroundZForCoord(x, y);
    }
    if (isfinite(gz) && gz > -90.0f) {
        z = gz + 0.5f;
    }
    ApplyPlayerPos(x, y, z);
    SAMP_LOGI("RPC_ScrSetPlayerPosFindZ: (%.2f, %.2f, %.2f)", x, y, z);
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
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->m_nHealth = hp;
        g_prevLocalHealth = hp;
        g_envDmgAccum = 0.0f;
        // Support RP downed/revive systems: if server heals a dead/downed player back above 0 HP,
        // cancel the local death-respawn timer and restore ped state, animations, camera & controls cleanly.
        if (hp > 0.0f && g_wasDead) {
            g_wasDead = false;
            if (ped->GetPedState() == PED_DEAD || ped->GetPedState() == PED_DIE || !ped->IsAlive()) {
                ped->SetInitialState(false);
                ped->SetUsesCollision(true);
            }
            CWorld::Players[0].PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            CGameLogic::GameState = CGameLogic::GAMESTATE_PLAYING;
            SampWorldPools::ClearPlayerAnimations(ped);
            TheCamera.RestoreWithJumpCut();
            if (g_serverControllable && !g_cefControlsLocked) {
                UnlockGameControls();
            }
        }
    }
}

static void RPC_OnSetPlayerArmour(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float ar = 0.0f;
    bs.Read(ar);
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->m_nArmour = ar;
        g_prevLocalArmour = ar;
    }
}

static void RPC_OnSetCameraPos(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float x = 0, y = 0, z = 0;
    bs.Read(x);
    bs.Read(y);
    bs.Read(z);
    g_camAttachedObjId = 0xFFFF;
    g_camPosInterp.active = false;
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
    g_camLookInterp.active = false;
    TheCamera.TakeControlNoEntity(CVector(x, y, z), (Int16)cutType, 1);
}

static void RPC_OnSetCameraBehindPlayer(RPCParameters *) {
    g_camAttachedObjId = 0xFFFF;
    g_camPosInterp.active = false;
    g_camLookInterp.active = false;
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
    g_camAttachedObjId = 0xFFFF;
    if (timeMs <= 16 || cutType == 2) {
        if (bSetPos) {
            g_camPosInterp.active = false;
            g_camPos = CVector(tx, ty, tz);
            TheCamera.SetCamPositionForFixedMode(g_camPos, CVector(0.0f, 0.0f, 0.0f));
        } else {
            g_camLookInterp.active = false;
            TheCamera.TakeControlNoEntity(CVector(tx, ty, tz), (Int16)cutType, 1);
        }
        return;
    }
    CamInterpState &st = bSetPos ? g_camPosInterp : g_camLookInterp;
    st.active = true;
    st.from[0] = fx; st.from[1] = fy; st.from[2] = fz;
    st.to[0] = tx; st.to[1] = ty; st.to[2] = tz;
    st.startMs = CTimer::m_snTimeInMillisecondsNonClipped;
    st.durationMs = (uint32_t)timeMs;
    st.cutType = cutType;
    if (bSetPos) {
        g_camPos = CVector(fx, fy, fz);
        TheCamera.SetCamPositionForFixedMode(g_camPos, CVector(0.0f, 0.0f, 0.0f));
    } else {
        TheCamera.TakeControlNoEntity(CVector(fx, fy, fz), (Int16)cutType, 1);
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
    ApplyServerWeather(weather);
    SAMP_LOGI("RPC_Weather: weather=%u", weather);
}

static void RPC_OnSetWorldTime(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t hour = 12;
    bs.Read(hour);
    ApplyServerTime(hour, 0);
    SAMP_LOGI("RPC_WorldTime: hour=%u", hour);
}

static void RPC_OnSetPlayerTime(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t hour = 12, minute = 0;
    bs.Read(hour);
    bs.Read(minute);
    ApplyServerTime(hour, minute);
    SAMP_LOGI("RPC_SetTimeEx: %02u:%02u", hour, minute);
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
    if (dialogId == -2) {
        RakNet::BitStream bs;
        if (response == 1) {
            uint8_t row = (listItem >= 0 && listItem < 12) ? (uint8_t)listItem : 0;
            bs.Write(row);
            g_rakClient->RPC(&RPC_MenuSelect, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
            SAMP_LOGI("Sent RPC_MenuSelect: row=%u", row);
        } else {
            g_rakClient->RPC(&RPC_MenuQuit, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
            SAMP_LOGI("Sent RPC_MenuQuit");
        }
        return;
    }
    const char *txt = inputText ? inputText : "";
    size_t rawLen = strlen(txt);
    uint8_t txtLen = (rawLen > 128) ? 128 : (uint8_t)rawLen;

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
    if (!text || text[0] == '\0') return;
    // When connected to the server, forward /fw, /krathong, /lantern to the server's
    // rl_festival_fs.pwn so Packet 249 syncs them to all nearby players.
    // Use /fwtest, /krathongtest, /lanterntest (or offline mode) for instant local preview.
    const bool localPreviewKrathong =
        (strncasecmp(text, "/krathongtest", 13) == 0 && (text[13] == '\0' || text[13] == ' ')) ||
        (!g_connected && strncasecmp(text, "/krathong", 9) == 0 && (text[9] == '\0' || text[9] == ' '));
    if (localPreviewKrathong) {
        CPlayerPed *ped = FindPlayerPed(-1);
        if (!ped) return;
        const char *arg = text + (strncasecmp(text, "/krathongtest", 13) == 0 ? 13 : 9);
        while (*arg == ' ') ++arg;
        int variant = atoi(arg);
        int modelId = (variant >= 1 && variant <= 5) ? (15215 + variant) : 15216;
        FireworkSystem::FloatKrathong(ped, modelId);
        char msg[96];
        snprintf(msg, sizeof(msg), "-> Floating Krathong (model %d, REALLIFE:lkd_kr_a/b). Use [1-5] for variants.", modelId);
        SampOverlay::AddChatMessage(0xFFB3D9FF, msg);
        return;
    }
    const bool localPreviewLantern =
        (strncasecmp(text, "/lanterntest", 12) == 0 && (text[12] == '\0' || text[12] == ' ')) ||
        (!g_connected && strncasecmp(text, "/lantern", 8) == 0 && (text[8] == '\0' || text[8] == ' '));
    if (localPreviewLantern) {
        CPlayerPed *ped = FindPlayerPed(-1);
        if (!ped) return;
        const char *arg = text + (strncasecmp(text, "/lanterntest", 12) == 0 ? 12 : 8);
        while (*arg == ' ') ++arg;
        int count = atoi(arg);
        FireworkSystem::ReleaseSkyLantern(ped, 15574);
        if (count > 1) {
            if (count > 30) count = 30;
            CVector p = ped->GetPosition();
            for (int i = 1; i < count; ++i) {
                float ang = (6.2831853f * (float)i) / (float)(count - 1);
                float dist = 4.0f + (float)(i % 6) * 2.5f;
                float zOff = 0.8f + (float)(i % 5) * 1.4f;
                FireworkSystem::SpawnSkyLanternAt(p.x + cosf(ang) * dist, p.y + sinf(ang) * dist, p.z + zOff, 15574);
            }
            char msg[96];
            snprintf(msg, sizeof(msg), "-> Released %d glowing sky lanterns (REALLIFE:lkd_khom)!", count);
            SampOverlay::AddChatMessage(0xFFD966FF, msg);
        } else {
            SampOverlay::AddChatMessage(0xFFD966FF, "-> Releasing glowing sky lantern (REALLIFE:lkd_khom). Try /lanterntest 15!");
        }
        return;
    }
    const bool localPreviewFw =
        (strncasecmp(text, "/fwtest", 7) == 0 && (text[7] == '\0' || text[7] == ' ')) ||
        (!g_connected && strncasecmp(text, "/fw", 3) == 0 && (text[3] == '\0' || text[3] == ' '));
    if (localPreviewFw) {
        const char *arg = text + (strncasecmp(text, "/fwtest", 7) == 0 ? 7 : 3);
        while (*arg == ' ') ++arg;

        if (strncasecmp(arg, "stop", 4) == 0) {
            FireworkSystem::ClearHandheld(FindPlayerPed(-1));
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Extinguished handheld firework.");
            return;
        }
        if (strncasecmp(arg, "hold", 4) == 0 && (arg[4] == '\0' || arg[4] == ' ')) {
            CPlayerPed *ped = FindPlayerPed(-1);
            if (!ped) return;
            const char *sub = arg + 4;
            while (*sub == ' ') ++sub;
            if (strncasecmp(sub, "sparkler", 8) == 0) {
                FireworkSystem::AttachHandheld(ped, 20.0f, 0, FireworkSystem::Pattern::Willow, 0xFFD26A);
                SampOverlay::AddChatMessage(0xFFD966FF, "-> Holding Golden Sparkler (20s). Use /fw stop to extinguish.");
            } else {
                FireworkSystem::Pattern shotPat = FireworkSystem::Pattern::Finale;
                if (strncasecmp(sub, "willow", 6) == 0) shotPat = FireworkSystem::Pattern::Willow;
                else if (strncasecmp(sub, "saturn", 6) == 0) shotPat = FireworkSystem::Pattern::Saturn;
                else if (strncasecmp(sub, "chrys", 5) == 0) shotPat = FireworkSystem::Pattern::Chrysanthemum;
                else if (strncasecmp(sub, "palm", 4) == 0) shotPat = FireworkSystem::Pattern::Palm;
                else if (strncasecmp(sub, "heart", 5) == 0) shotPat = FireworkSystem::Pattern::Heart;
                else if (strncasecmp(sub, "star", 4) == 0) shotPat = FireworkSystem::Pattern::Star;
                FireworkSystem::AttachHandheld(ped, 16.0f, 5, shotPat, 0xFFD26A);
                SampOverlay::AddChatMessage(0xFFD966FF, "-> Holding Roman Candle firework (5 shots, face lit). Use /fw hold sparkler or /fw stop.");
            }
            return;
        }

        FireworkSystem::Pattern pat = FireworkSystem::Pattern::Finale;
        const char *label = "Grand Finale";
        if (strncasecmp(arg, "willow", 6) == 0 || strcmp(arg, "0") == 0) {
            pat = FireworkSystem::Pattern::Willow;
            label = "Golden Brocade / Willow";
        } else if (strncasecmp(arg, "saturn", 6) == 0 || strcmp(arg, "1") == 0) {
            pat = FireworkSystem::Pattern::Saturn;
            label = "Saturn (Ring + Core)";
        } else if (strncasecmp(arg, "chrys", 5) == 0 || strcmp(arg, "2") == 0) {
            pat = FireworkSystem::Pattern::Chrysanthemum;
            label = "Chrysanthemum";
        } else if (strncasecmp(arg, "palm", 4) == 0 || strcmp(arg, "3") == 0) {
            pat = FireworkSystem::Pattern::Palm;
            label = "Palm Tree";
        } else if (strncasecmp(arg, "heart", 5) == 0 || strcmp(arg, "4") == 0) {
            pat = FireworkSystem::Pattern::Heart;
            label = "Heart";
        } else if (strncasecmp(arg, "star", 4) == 0 || strcmp(arg, "5") == 0) {
            pat = FireworkSystem::Pattern::Star;
            label = "5-Point Star";
        } else if (arg[0] == '\0' || strncasecmp(arg, "finale", 6) == 0 || strcmp(arg, "6") == 0) {
            pat = FireworkSystem::Pattern::Finale;
            label = "Grand Finale";
        } else {
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Usage: /fw [willow|saturn|chrys|palm|heart|star|finale]");
            return;
        }

        CVector base = FindPlayerCoors(-1);
        const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
        float fx = cam.Front.x;
        float fy = cam.Front.y;
        float flen = sqrtf(fx * fx + fy * fy);
        if (flen > 0.001f) { fx /= flen; fy /= flen; } else { fx = 0.0f; fy = 1.0f; }

        float lx = base.x + fx * 34.0f;
        float ly = base.y + fy * 34.0f;
        float lz = base.z;
        if (pat == FireworkSystem::Pattern::Finale) {
            FireworkSystem::LaunchFinale(lx, ly, lz, fx, fy);
        } else {
            FireworkSystem::Launch(lx, ly, lz, pat);
        }
        char msg[128];
        snprintf(msg, sizeof(msg), "-> Launched firework: %s (types: willow, saturn, chrys, palm, heart, star, finale)", label);
        SampOverlay::AddChatMessage(0xFFD966FF, msg);
        return;
    }
    const bool localPreviewFx =
        (strncasecmp(text, "/fxtest", 7) == 0 && (text[7] == '\0' || text[7] == ' ')) ||
        (!g_connected && strncasecmp(text, "/fx", 3) == 0 && (text[3] == '\0' || text[3] == ' '));
    if (localPreviewFx) {
        const char *arg = text + (strncasecmp(text, "/fxtest", 7) == 0 ? 7 : 3);
        while (*arg == ' ') ++arg;

        FashionFxSystem::Style st = FashionFxSystem::Style::None;
        const char *label = nullptr;
        uint32_t customHex = 0;

        char token[32] = {};
        char colorTok[32] = {};
        sscanf(arg, "%31s %31s", token, colorTok);
        if (colorTok[0] != '\0') {
            const char *hexStart = (colorTok[0] == '#') ? colorTok + 1 : colorTok;
            customHex = (uint32_t)strtoul(hexStart, nullptr, 16) & 0x00FFFFFFu;
        }

        if (token[0] == '\0' || strcasecmp(token, "help") == 0) {
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Fashion FX preview: /fxtest [neon|fire|ice|sakura|rune|rainbow|lightning|shadow|vip|dragon|butterfly|file <name>|off] [RRGGBB]");
            return;
        } else if (strcasecmp(token, "file") == 0 && colorTok[0] != '\0') {
            FashionFxSystem::SetPlayerCustomFxName(0xFFFF, colorTok);
            char msg[128];
            snprintf(msg, sizeof(msg), "-> Loaded custom Fashion FX: reallife/fx/%s.json", colorTok);
            SampOverlay::AddChatMessage(0x66F0FFFF, msg);
            return;
        } else if (strcasecmp(token, "off") == 0 || strcasecmp(token, "stop") == 0 || strcmp(token, "0") == 0) {
            FashionFxSystem::ClearPlayerFx(0xFFFF);
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Fashion FX: OFF");
            return;
        } else if (strncasecmp(token, "neon", 4) == 0 || strcmp(token, "1") == 0) {
            st = FashionFxSystem::Style::NeonRibbon;
            label = "Neon Cyber Ribbon Trail";
        } else if (strncasecmp(token, "fire", 4) == 0 || strcmp(token, "2") == 0) {
            st = FashionFxSystem::Style::FireFootsteps;
            label = "Inferno Flame Footsteps";
        } else if (strncasecmp(token, "ice", 3) == 0 || strncasecmp(token, "frost", 5) == 0 || strcmp(token, "3") == 0) {
            st = FashionFxSystem::Style::IceFootsteps;
            label = "Frost Crystal Footsteps";
        } else if (strncasecmp(token, "sakura", 6) == 0 || strncasecmp(token, "petal", 5) == 0 || strcmp(token, "4") == 0) {
            st = FashionFxSystem::Style::SakuraFootsteps;
            label = "Sakura Blossom Footsteps";
        } else if (strncasecmp(token, "rune", 4) == 0 || strncasecmp(token, "magic", 5) == 0 || strcmp(token, "5") == 0) {
            st = FashionFxSystem::Style::GroundRune;
            label = "Arcane Ground Magic Circle";
        } else if (strncasecmp(token, "rain", 4) == 0 || strncasecmp(token, "prism", 5) == 0 || strcmp(token, "6") == 0) {
            st = FashionFxSystem::Style::RainbowTrail;
            label = "Prismatic Rainbow Trail";
        } else if (strncasecmp(token, "light", 5) == 0 || strncasecmp(token, "thund", 5) == 0 || strcmp(token, "7") == 0) {
            st = FashionFxSystem::Style::LightningAura;
            label = "Lightning / Thunder Aura";
        } else if (strncasecmp(token, "shadow", 6) == 0 || strncasecmp(token, "void", 4) == 0 || strncasecmp(token, "phantom", 7) == 0 || strcmp(token, "8") == 0) {
            st = FashionFxSystem::Style::ShadowPhantom;
            label = "Shadow / Void Phantom";
        } else if (strncasecmp(token, "vip", 3) == 0 || strncasecmp(token, "gold", 4) == 0 || strncasecmp(token, "crown", 5) == 0 || strcmp(token, "9") == 0) {
            st = FashionFxSystem::Style::GoldenVip;
            label = "Golden VIP Royal Crown Aura";
        } else if (strncasecmp(token, "dragon", 6) == 0 || strncasecmp(token, "super", 5) == 0 || strncasecmp(token, "aura", 4) == 0 || strncasecmp(token, "ssj", 3) == 0 || strcmp(token, "10") == 0) {
            st = FashionFxSystem::Style::DragonAura;
            label = "Super Aura / Dragon Energy";
        } else if (strncasecmp(token, "butter", 6) == 0 || strncasecmp(token, "bfly", 4) == 0 || strcmp(token, "11") == 0) {
            st = FashionFxSystem::Style::Butterflies;
            label = "3D Glowing Butterflies Aura";
        } else {
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Unknown FX style. Try: /fxtest [neon|fire|ice|sakura|rune|rainbow|lightning|shadow|vip|dragon|butterfly|file <name>|off]");
            return;
        }

        FashionFxSystem::SetPlayerFx(0xFFFF, st, customHex, 0, 1.0f, 0);
        char msg[128];
        snprintf(msg, sizeof(msg), "-> Fashion FX enabled: %s (use /fxtest off to clear)", label);
        SampOverlay::AddChatMessage(0x66F0FFFF, msg);
        return;
    }
    if (strncasecmp(text, "/wskintest", 10) == 0 && (text[10] == '\0' || text[10] == ' ')) {
        const char *arg = text + 10;
        while (*arg == ' ') ++arg;
        CPlayerPed *ped = FindPlayerPed(-1);
        int wid = ped ? (int)ped->GetWeapon()->GetWeaponType() : 0;
        if (wid <= 0 || wid >= WeaponSkinSystem::kMaxWeaponId) {
            SampOverlay::AddChatMessage(0xFF9966FF, "-> Hold a weapon in your hand first, then use /wskintest [gold|red|cyan|purple|pink|green|white|off|RRGGBB]");
            return;
        }
        if (arg[0] == '\0' || strcasecmp(arg, "help") == 0) {
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Weapon skin preview: /wskintest [gold|red|cyan|purple|pink|green|white|off|RRGGBB]");
            return;
        }
        if (strcasecmp(arg, "off") == 0 || strcasecmp(arg, "reset") == 0) {
            WeaponSkinSystem::ClearWeaponSkin(0xFFFF, (uint8_t)wid);
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> Weapon skin cleared for current weapon.");
            return;
        }
        uint32_t rgba = 0xFBBF24FFu;
        const char *label = "Custom";
        if (strcasecmp(arg, "gold") == 0)        { rgba = 0xFBBF24FFu; label = "24K Gold"; }
        else if (strcasecmp(arg, "red") == 0)    { rgba = 0xEF4444FFu; label = "Crimson Blaze"; }
        else if (strcasecmp(arg, "cyan") == 0)   { rgba = 0x22D3EEFFu; label = "Cyber Cyan"; }
        else if (strcasecmp(arg, "purple") == 0) { rgba = 0xA855F7FFu; label = "Hyperion Violet"; }
        else if (strcasecmp(arg, "pink") == 0)   { rgba = 0xFF4DA6FFu; label = "Neon Pink"; }
        else if (strcasecmp(arg, "green") == 0)  { rgba = 0x10B981FFu; label = "Emerald Ronin"; }
        else if (strcasecmp(arg, "white") == 0)  { rgba = 0xE2E8F0FFu; label = "Glacier White"; }
        else {
            const char *hx = (arg[0] == '#') ? arg + 1 : arg;
            uint32_t rgb = (uint32_t)strtoul(hx, nullptr, 16) & 0x00FFFFFFu;
            rgba = (rgb << 8) | 0xFFu;
        }
        WeaponSkinSystem::WeaponSkinEntry e{};
        e.active = true;
        e.flags = WeaponSkinSystem::kFlagColor;
        e.colorRGBA = rgba;
        WeaponSkinSystem::SetWeaponSkin(0xFFFF, (uint8_t)wid, e);
        char msg[128];
        snprintf(msg, sizeof(msg), "-> Applied weapon skin '%s' to weapon ID %d (use /wskintest off to clear)", label, wid);
        SampOverlay::AddChatMessage(0xFFD966FF, msg);
        return;
    }
    if (strncasecmp(text, "/debug", 6) == 0 && (text[6] == '\0' || text[6] == ' ')) {
        bool on = SampOverlay::ToggleDebugHud();
        SampOverlay::AddChatMessage(0xA9C4E4FF, on ? "-> Debug HUD: ON" : "-> Debug HUD: OFF");
        return;
    }
    if (strncasecmp(text, "/fpslimit", 9) == 0 && (text[9] == '\0' || text[9] == ' ')) {
        const char *arg = text + 9;
        while (*arg == ' ') ++arg;
        if (*arg == '\0') {
            char msg[96];
            if (g_cfg.fpsLimit <= 0)
                snprintf(msg, sizeof(msg), "-> FPS limit: Unlimited (use /fpslimit <0|20-999>)");
            else
                snprintf(msg, sizeof(msg), "-> FPS limit: %d (use /fpslimit 0 to unlock)", g_cfg.fpsLimit);
            SampOverlay::AddChatMessage(0xA9C4E4FF, msg);
            return;
        }
        int val = atoi(arg);
        if (val <= 0) {
            g_cfg.fpsLimit = 0;
            SampOverlay::AddChatMessage(0xA9C4E4FF, "-> FPS limit unlocked (Unlimited).");
        } else {
            if (val < 20) val = 20;
            if (val > 999) val = 999;
            g_cfg.fpsLimit = val;
            char msg[64];
            snprintf(msg, sizeof(msg), "-> Frame limiter: %d FPS", g_cfg.fpsLimit);
            SampOverlay::AddChatMessage(0xA9C4E4FF, msg);
        }
        SAMP_LOGI("Client /fpslimit set to %d", g_cfg.fpsLimit);
        return;
    }
    if (!g_rakClient) return;
    if (text[0] == '/') {
        uint32_t len = (uint32_t)strlen(text);
        RakNet::BitStream bs;
        bs.Write(len);
        bs.Write(text, len);
        g_rakClient->RPC(&RPC_ServerCommand, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_ServerCommand: %s", text);
    } else {
        size_t rawLen = strlen(text);
        if (rawLen > 144) {
            rawLen = 144;
            // Avoid slicing a multi-byte UTF-8 sequence (e.g. 3-byte Khmer codepoint) in half
            while (rawLen > 0 && ((unsigned char)text[rawLen] & 0xC0) == 0x80) {
                --rawLen;
            }
        }
        uint8_t len = (uint8_t)rawLen;
        RakNet::BitStream bs;
        bs.Write(len);
        bs.Write(text, len);
        g_rakClient->RPC(&RPC_Chat, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_Chat: %.*s", (int)len, text);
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
    if (!bs.Read(playerId)) return;
    bs.Read(reason);
    SampWorldPools::OnServerQuit(playerId);
    RealLifeProtocols::OnRemotePlayerQuit(playerId);
    FashionFxSystem::OnRemotePlayerQuit(playerId);
    WeaponSkinSystem::OnRemotePlayerQuit(playerId);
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
    if (!bs.Read((char *)&nv, sizeof(NewVehicleWire))) return;
    int c1 = (nv.bodyColor1 >= 0 && nv.bodyColor1 <= 255) ? nv.bodyColor1 : (int)nv.color1;
    int c2 = (nv.bodyColor2 >= 0 && nv.bodyColor2 <= 255) ? nv.bodyColor2 : (int)nv.color2;
    SampWorldPools::AddVehicle(nv.vehicleId, nv.modelId, nv.pos[0], nv.pos[1], nv.pos[2],
                               nv.rotZ, c1, c2, nv.health, nv.interior,
                               nv.doorDamage, nv.panelDamage, nv.lightDamage, nv.tireDamage,
                               nv.addSiren, nv.modSlots, nv.paintJob);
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
    if (!bs.Read(objId) || !bs.Read(modelId) ||
        !bs.Read(x) || !bs.Read(y) || !bs.Read(z) ||
        !bs.Read(rx) || !bs.Read(ry) || !bs.Read(rz)) {
        return;
    }
    SampWorldPools::CreateObject(objId, (int)modelId, x, y, z, rx, ry, rz);

    float drawDist = 0.0f;
    uint8_t noCamCol = 0;
    uint16_t attachVehId = 0xFFFF;
    uint16_t attachObjId = 0xFFFF;
    if (bs.GetNumberOfUnreadBits() >= (4 + 1 + 2 + 2) * 8 &&
        bs.Read(drawDist) && bs.Read(noCamCol) && bs.Read(attachVehId) && bs.Read(attachObjId)) {
        if (drawDist > 0.0f) SampWorldPools::SetObjectDrawDistance(objId, drawDist);
        if (noCamCol) SampWorldPools::SetObjectNoCameraCol(objId, true);
        if (attachVehId != 0xFFFF || attachObjId != 0xFFFF) {
            float aox = 0, aoy = 0, aoz = 0, arx = 0, ary = 0, arz = 0;
            uint8_t syncRot = 1;
            if (bs.Read(aox) && bs.Read(aoy) && bs.Read(aoz) &&
                bs.Read(arx) && bs.Read(ary) && bs.Read(arz) && bs.Read(syncRot)) {
                if (attachVehId != 0xFFFF) {
                    SampWorldPools::AttachObjectToVehicle(objId, attachVehId, aox, aoy, aoz, arx, ary, arz);
                } else if (attachObjId != 0xFFFF) {
                    SampWorldPools::AttachObjectToObject(objId, attachObjId, aox, aoy, aoz, arx, ary, arz, syncRot != 0);
                }
            }
        }
        // Inline object materials / material text (SA-MP 0.3.7)
        uint8_t texCount = 0;
        if (bs.GetNumberOfUnreadBits() >= 8 && bs.Read(texCount)) {
            for (uint8_t mi = 0; mi < texCount && mi < 16 && bs.GetNumberOfUnreadBits() >= 16; ++mi) {
                uint8_t matType = 0, matIndex = 0;
                if (!bs.Read(matType) || !bs.Read(matIndex)) break;
                if (matType == 1) {
                    int16_t matModel = 0;
                    uint8_t txdLen = 0, texLen = 0;
                    char txdName[64] = {}, texName[64] = {};
                    uint32_t matCol = 0;
                    if (!bs.Read(matModel) || !bs.Read(txdLen)) break;
                    if (txdLen > 0) {
                        uint8_t r = txdLen < sizeof(txdName) - 1 ? txdLen : (uint8_t)(sizeof(txdName) - 1);
                        bs.Read(txdName, r);
                        if (txdLen > r) bs.IgnoreBits((int)(txdLen - r) * 8);
                        txdName[r] = '\0';
                    }
                    if (!bs.Read(texLen)) break;
                    if (texLen > 0) {
                        uint8_t r = texLen < sizeof(texName) - 1 ? texLen : (uint8_t)(sizeof(texName) - 1);
                        bs.Read(texName, r);
                        if (texLen > r) bs.IgnoreBits((int)(texLen - r) * 8);
                        texName[r] = '\0';
                    }
                    if (!bs.Read(matCol)) break;
                    SampWorldPools::SetObjectMaterial(objId, matIndex, matModel, txdName, texName, matCol);
                } else if (matType == 2) {
                    uint8_t matSize = 0, fontLen = 0, fontSize = 0, bold = 0, align = 0;
                    char fontName[64] = {}, text[2048] = {};
                    uint32_t fontColor = 0, backColor = 0;
                    if (!bs.Read(matSize) || !bs.Read(fontLen)) break;
                    if (fontLen > 0) {
                        uint8_t r = fontLen < sizeof(fontName) - 1 ? fontLen : (uint8_t)(sizeof(fontName) - 1);
                        bs.Read(fontName, r);
                        if (fontLen > r) bs.IgnoreBits((int)(fontLen - r) * 8);
                        fontName[r] = '\0';
                    }
                    if (!bs.Read(fontSize) || !bs.Read(bold) || !bs.Read(fontColor) || !bs.Read(backColor) || !bs.Read(align)) break;
                    StringCompressor::Instance()->DecodeString(text, sizeof(text), &bs);
                    SampWorldPools::SetObjectMaterialText(objId, matIndex, matSize, fontName, fontSize, bold,
                                                          fontColor, backColor, align, text);
                } else {
                    break;
                }
            }
        }
    }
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
    if (CPlayerPed *ped = GetLocalPed()) {
        if (!ped->m_nPedFlags.bInVehicle && weaponId > 0 && weaponId <= 46) {
            ped->MakeChangesForNewWeapon((eWeaponType)weaponId);
        }
    }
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
            ped->MakeChangesForNewWeapon((eWeaponType)weaponId);
        }
    }
}

static void RPC_OnRemovePlayerFromVehicle(RPCParameters *) {
    if (CPlayerPed *ped = GetLocalPed()) {
        SampWorldPools::RemovePedFromVehicle(ped);
    }
    // Prevent SendLocalSync from firing a false client-initiated RPC_ExitVehicle
    g_lastVehicleId = 0xFFFF;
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
        // Prevent SendLocalSync from firing a false client-initiated RPC_EnterVehicle
        g_lastVehicleId = vehId;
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
    g_lastSyncedInterior = interior;
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->SetAreaCode(interior);
    }
}

static void RPC_OnSetGravity(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    float grav = 0.008f;
    bs.Read(grav);
    if (isfinite(grav) && grav >= -0.05f && grav <= 0.1f) {
        SampHook_SetGravity(grav);
        SAMP_LOGI("RPC_ScrSetGravity: %.5f", grav);
    }
}

static void ApplyDrunkVisual(CPlayerPed *ped) {
    if (!ped || !ped->GetPlayerData()) return;
    uint8_t visual = 0;
    if (g_drunkLevel > 2000) {
        uint32_t v = (g_drunkLevel - 2000) / 188;
        visual = (v > 255) ? 255 : (uint8_t)v;
    }
    if (visual != g_lastVisualDrunk) {
        ped->GetPlayerData()->m_nDrunkenness = visual;
        ped->GetPlayerData()->m_bFadeDrunkenness = false;
        if (visual == 0) {
            CMBlur::ClearDrunkBlur();
        }
        g_lastVisualDrunk = visual;
    }
}

static void RPC_OnSetPlayerDrunkLevel(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    int32_t level = 0;
    bs.Read(level);
    if (level < 0) level = 0;
    if (level > 50000) level = 50000;
    g_drunkLevel = (uint32_t)level;
    ApplyDrunkVisual(GetLocalPed());
}

static void RPC_OnGameModeRestart(RPCParameters *) {
    SAMP_LOGI("RPC_GameModeRestart: resetting world state");
    SampOverlay::AddChatMessage(0x88CCFFFF, "The server is restarting...");
    SampVoiceClient::OnDisconnect();
    OmpCefHandshake::Stop();
    SampOverlay::ClearAllTextDraws();
    ResetWorldRpcs();
    SampWorldPools::ResetAll();
    RealLifeProtocols::ResetAll();
    FireworkSystem::ResetAll();
    FashionFxSystem::ResetAll();
    WeaponSkinSystem::ResetAll();
    CinematicCam::Reset();
    SampHook_SetGravity(0.008f);
    SampHook_SetUseCJWalk(false);
    g_spawned = false;
    g_hasSpawnInfo = false;
    g_inited = false;
    g_lastVehicleId = 0xFFFF;
    g_drunkLevel = 0;
    CWorld::Players[0].Score = 0;
    CWorld::Players[0].DisplayScore = 0;
    CGame::currArea = AREA_MAIN_MAP;
    g_lastSyncedInterior = 0;
    if (CPlayerPed *ped = GetLocalPed()) {
        ped->SetAreaCode(0);
        ped->ClearWeapons();
    }
}

static void SendStatsUpdateIfNeeded(uint32_t nowMs) {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    if (nowMs - g_lastStatsSentMs < 1000) return;
    int32_t curMoney = CWorld::Players[0].Score;
    if (curMoney != g_lastSyncedMoney || g_drunkLevel != g_lastSyncedDrunkLevel || g_lastStatsSentMs == 0) {
        g_lastStatsSentMs = nowMs;
        g_lastSyncedMoney = curMoney;
        g_lastSyncedDrunkLevel = g_drunkLevel;
        RakNet::BitStream bs;
        bs.Write((uint8_t)ID_STATS_UPDATE);
        bs.Write(curMoney);
        bs.Write((int32_t)g_drunkLevel);
        g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE, 0);
    }
}

static void RPC_OnToggleCameraTarget(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint8_t enable = 0;
    if (!bs.Read(enable)) return;
    g_cameraTargetEnabled = (enable != 0);
    g_camTargetObj = g_camTargetVeh = g_camTargetPlayer = g_camTargetActor = 0xFFFF;
    SAMP_LOGI("RPC_ScrToggleCameraTarget: %u", enable);
}

static void SendCameraTargetIfNeeded(uint32_t nowMs) {
    if (!g_cameraTargetEnabled || !g_rakClient || !g_connected || !g_spawned) return;
    if ((nowMs - g_lastCameraTargetMs) < 100) return;
    g_lastCameraTargetMs = nowMs;

    const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    CVector origin = cam.Source;
    CVector dir = cam.Front;
    float len = dir.Magnitude();
    if (len < 0.001f) return;
    dir.x /= len; dir.y /= len; dir.z /= len;
    CVector end(origin.x + dir.x * 60.0f, origin.y + dir.y * 60.0f, origin.z + dir.z * 60.0f);

    CPlayerPed *ped = GetLocalPed();
    CEntity *prevIgnore = CWorld::pIgnoreEntity;
    if (ped) CWorld::pIgnoreEntity = (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) ? (CEntity *)ped->m_pMyVehicle : (CEntity *)ped;
    CColPoint colPt;
    CEntity *hitEnt = nullptr;
    bool hit = CWorld::ProcessLineOfSight(origin, end, colPt, hitEnt, true, true, true, true, false, false, false, true);
    CWorld::pIgnoreEntity = prevIgnore;

    uint16_t objId = 0xFFFF, vehId = 0xFFFF, plrId = 0xFFFF, actId = 0xFFFF;
    if (hit && hitEnt) {
        if (hitEnt->GetType() == ENTITY_TYPE_OBJECT) {
            objId = SampWorldPools::FindObjectId((CObject *)hitEnt);
        } else if (hitEnt->GetType() == ENTITY_TYPE_VEHICLE) {
            vehId = SampWorldPools::FindVehicleId((CVehicle *)hitEnt);
        } else if (hitEnt->GetType() == ENTITY_TYPE_PED) {
            plrId = SampWorldPools::FindPlayerId((CPed *)hitEnt);
            if (plrId == 0xFFFF) actId = SampWorldPools::FindActorId((CPed *)hitEnt);
        }
    }

    if (objId != g_camTargetObj || vehId != g_camTargetVeh ||
        plrId != g_camTargetPlayer || actId != g_camTargetActor) {
        g_camTargetObj = objId;
        g_camTargetVeh = vehId;
        g_camTargetPlayer = plrId;
        g_camTargetActor = actId;
        RakNet::BitStream bs;
        bs.Write(objId);
        bs.Write(vehId);
        bs.Write(plrId);
        bs.Write(actId);
        g_rakClient->RPC(&RPC_CameraTargetUpdate, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
    }
}

static void SendWeaponsUpdateIfNeeded(uint32_t nowMs) {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    if (nowMs - g_lastWeaponsSentMs < 250) return;
    CPlayerPed *ped = GetLocalPed();
    if (!ped || ped->m_nPedFlags.bInVehicle) return;

    uint16_t tgtPlayer = 0xFFFF;
    uint16_t tgtActor = 0xFFFF;
    CEntity *lockEnt = ped->GetWeaponLockOnTarget();
    if (!lockEnt) lockEnt = ped->GetMagnetizeTarget();
    if (lockEnt && lockEnt->GetType() == ENTITY_TYPE_PED) {
        tgtPlayer = SampWorldPools::FindPlayerId((CPed *)lockEnt);
        if (tgtPlayer == 0xFFFF) {
            tgtActor = SampWorldPools::FindActorId((CPed *)lockEnt);
        }
    }

    bool changed = (tgtPlayer != g_lastWeaponTargetPlayer || tgtActor != g_lastWeaponTargetActor);
    for (int i = 0; i < PED_NUM_WEAPON_SLOTS; ++i) {
        uint8_t wt = (uint8_t)ped->m_WeaponSlots[i].m_eWeaponType;
        int32_t ammoRaw = ped->m_WeaponSlots[i].m_nAmmoTotal;
        uint16_t ammo = (ammoRaw > 0) ? (uint16_t)(ammoRaw > 0xFFFF ? 0xFFFF : ammoRaw) : 0;
        if (g_lastWeaponSlotType[i] != wt || g_lastWeaponSlotAmmo[i] != ammo) {
            g_lastWeaponSlotType[i] = wt;
            g_lastWeaponSlotAmmo[i] = ammo;
            changed = true;
        }
    }
    if (!changed) return;
    g_lastWeaponsSentMs = nowMs;
    g_lastWeaponTargetPlayer = tgtPlayer;
    g_lastWeaponTargetActor = tgtActor;

    RakNet::BitStream bs;
    bs.Write((uint8_t)ID_WEAPONS_UPDATE);
    bs.Write(tgtPlayer);
    bs.Write(tgtActor);
    for (int i = 0; i < PED_NUM_WEAPON_SLOTS; ++i) {
        bs.Write((uint8_t)i);
        bs.Write(g_lastWeaponSlotType[i]);
        bs.Write(g_lastWeaponSlotAmmo[i]);
    }
    g_rakClient->Send(&bs, HIGH_PRIORITY, RELIABLE, 0);
}

static void CheckInteriorSync() {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    uint8_t curInt = (uint8_t)CGame::currArea;
    if (curInt != g_lastSyncedInterior) {
        g_lastSyncedInterior = curInt;
        RakNet::BitStream bs;
        bs.Write(curInt);
        g_rakClient->RPC(&RPC_SetInteriorId, &bs, HIGH_PRIORITY, RELIABLE, 0, false,
                         UNASSIGNED_NETWORK_ID, nullptr);
        SAMP_LOGI("Sent RPC_SetInteriorId: %u", curInt);
    }
}

static void ScheduleReconnect(uint32_t delayMs) {
    g_connected = false;
    g_spawned = false;
    g_inited = false;
    g_needReconnect = true;
    g_reconnectAtMs = CTimer::m_snTimeInMillisecondsNonClipped + delayMs;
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
    char text[384] = {};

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

    SampWorldPools::CreateTextLabel3D(id, color, x, y, z, drawDist, testLOS != 0,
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
    td.modelId = tx.wModelID;
    td.rotX = tx.fRotX;
    td.rotY = tx.fRotY;
    td.rotZ = tx.fRotZ;
    td.zoom = tx.fZoom;
    td.color1 = tx.wColor1;
    td.color2 = tx.wColor2;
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

static void SendClickPlayer(uint16_t playerId) {
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(playerId);
    bs.Write((uint8_t)0); // CLICK_SOURCE_SCOREBOARD
    g_rakClient->RPC(&RPC_ClickPlayer, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGI("Sent RPC_ClickPlayer: pid=%u", playerId);
}

static void OnObjectEditUpdate(bool playerObject, uint16_t objectId, uint32_t response,
                               float x, float y, float z, float rx, float ry, float rz) {
    SampWorldPools::SetObjectPos(objectId, x, y, z);
    SampWorldPools::SetObjectRot(objectId, rx, ry, rz);
    if (!g_rakClient || !g_connected) return;
    RakNet::BitStream bs;
    bs.Write(playerObject);
    bs.Write(objectId);
    bs.Write(response);
    bs.Write(x); bs.Write(y); bs.Write(z);
    bs.Write(rx); bs.Write(ry); bs.Write(rz);
    g_rakClient->RPC(&RPC_EditObject, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
}

static void OnAttachedObjectEditUpdate(uint32_t response, uint32_t slot, int modelId, int boneId,
                                       const float off[3], const float rot[3], const float scale[3],
                                       uint32_t col1, uint32_t col2) {
    if (CPlayerPed *ped = GetLocalPed()) {
        SampWorldPools::SetPedAttachedObject(ped, slot, true, modelId, boneId, off, rot, scale, col1, col2);
    }
    if (!g_rakClient || !g_connected) return;
    if (response == 2) return; // SA-MP EditAttachedObject RPC is sent on Save (1) or Cancel (0)
    RakNet::BitStream bs;
    bs.Write(response);
    bs.Write(slot);
    bs.Write((uint32_t)modelId);
    bs.Write((uint32_t)boneId);
    bs.Write(off[0]); bs.Write(off[1]); bs.Write(off[2]);
    bs.Write(rot[0]); bs.Write(rot[1]); bs.Write(rot[2]);
    bs.Write(scale[0]); bs.Write(scale[1]); bs.Write(scale[2]);
    bs.Write(col1);
    bs.Write(col2);
    g_rakClient->RPC(&RPC_EditAttachedObject, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                     UNASSIGNED_NETWORK_ID, nullptr);
}

static void RPC_OnEditObject(RPCParameters *params) {
    if (!params) return;
    if (!params->input || params->numberOfBitsOfData < 16) {
        // SelectObject mode (0 bits payload): select nearest SA-MP object in camera view
        const CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
        CVector origin = cam.Source;
        CVector dir = cam.Front;
        float len = dir.Magnitude();
        if (len > 0.001f && g_rakClient && g_connected) {
            dir.x /= len; dir.y /= len; dir.z /= len;
            CVector end(origin.x + dir.x * 60.0f, origin.y + dir.y * 60.0f, origin.z + dir.z * 60.0f);
            CColPoint cp;
            CEntity *hitEnt = nullptr;
            if (CWorld::ProcessLineOfSight(origin, end, cp, hitEnt, false, false, false, true, false, false, false, false) &&
                hitEnt && hitEnt->GetType() == ENTITY_TYPE_OBJECT) {
                uint16_t oid = SampWorldPools::FindObjectId((CObject *)hitEnt);
                if (oid != 0xFFFF) {
                    float ox = 0, oy = 0, oz = 0;
                    SampWorldPools::GetObjectPos(oid, ox, oy, oz);
                    int modelId = SampWorldPools::GetObjectModelId(oid);
                    RakNet::BitStream bso;
                    bso.Write((uint32_t)1); // SELECT_OBJECT_GLOBAL_OBJECT
                    bso.Write(oid);
                    bso.Write((uint32_t)modelId);
                    bso.Write(ox); bso.Write(oy); bso.Write(oz);
                    g_rakClient->RPC(&RPC_EnterEditObject, &bso, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                                     UNASSIGNED_NETWORK_ID, nullptr);
                }
            }
        }
        return;
    }
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    bool playerObject = false;
    uint16_t objId = 0xFFFF;
    if (!bs.Read(playerObject) || !bs.Read(objId)) return;
    float x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0;
    if (SampWorldPools::GetObjectPos(objId, x, y, z)) {
        SampWorldPools::GetObjectRot(objId, rx, ry, rz);
        SampOverlay::OpenObjectEditor(playerObject, objId, x, y, z, rx, ry, rz);
        SAMP_LOGI("RPC_ScrEditObject: playerObj=%d objId=%u", playerObject ? 1 : 0, objId);
    }
}

static void RPC_OnEditAttachedObject(RPCParameters *params) {
    if (!params || !params->input) return;
    RakNet::BitStream bs(params->input, (params->numberOfBitsOfData / 8) + 1, false);
    uint32_t slot = 0;
    if (!bs.Read(slot)) return;
    if (CPlayerPed *ped = GetLocalPed()) {
        int modelId = 0, boneId = 1;
        float off[3] = {}, rot[3] = {}, scale[3] = {1.0f, 1.0f, 1.0f};
        uint32_t col1 = 0, col2 = 0;
        if (SampWorldPools::GetPedAttachedObject(ped, slot, modelId, boneId, off, rot, scale, col1, col2)) {
            SampOverlay::OpenAttachedObjectEditor(slot, modelId, boneId, off, rot, scale, col1, col2);
            SAMP_LOGI("RPC_EditAttachedObject: slot=%u model=%d bone=%d", slot, modelId, boneId);
        }
    }
}

static void CheckPauseMapWaypoint() {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    for (int i = 0; i < MAX_RADAR_TRACES; ++i) {
        const sRadarTrace &tr = CRadar::ms_RadarTrace[i];
        if (tr.bTrackingBlip && tr.nBlipSprite == RADAR_SPRITE_WAYPOINT) {
            float wx = tr.position.x;
            float wy = tr.position.y;
            if (!g_hasLastMapMarker || fabsf(wx - g_lastMapMarkerX) > 1.0f || fabsf(wy - g_lastMapMarkerY) > 1.0f) {
                g_hasLastMapMarker = true;
                g_lastMapMarkerX = wx;
                g_lastMapMarkerY = wy;
                float wz = CWorld::FindGroundZForCoord(wx, wy);
                RakNet::BitStream bs;
                bs.Write(wx);
                bs.Write(wy);
                bs.Write(wz);
                g_rakClient->RPC(&RPC_MapMarker, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false,
                                 UNASSIGNED_NETWORK_ID, nullptr);
                SAMP_LOGI("Sent RPC_MapMarker: (%.1f, %.1f, %.1f)", wx, wy, wz);
            }
            return;
        }
    }
    g_hasLastMapMarker = false;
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

    // Detect server voice-range GameText notifications (both 9-level "VOICE RANGE: Xm" and legacy presets)
    // so the local player immediately sees the 3D double-helix neon ring when pressing Z / /vrange.
    {
        char upper[256] = {};
        int outIdx = 0;
        for (int i = 0; i < len && outIdx < 254; ++i) {
            if (text[i] == '~' && i + 2 < len && text[i + 2] == '~') {
                i += 2;
                continue;
            }
            char c = text[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            upper[outIdx++] = c;
        }
        upper[outIdx] = '\0';

        if (const char *p = strstr(upper, "VOICE RANGE")) {
            // Parse first number in "VOICE RANGE: 18M (5/9)"
            while (*p && (*p < '0' || *p > '9')) ++p;
            if (*p >= '0' && *p <= '9') {
                float dist = (float)atof(p);
                if (dist >= 1.0f && dist <= 150.0f) {
                    SampVoiceClient::NotifyLocalVoiceRange(dist);
                }
            }
        } else if (strstr(upper, "VOICE WHISPER")) {
            SampVoiceClient::NotifyLocalVoiceRange(8.0f);
        } else if (strstr(upper, "VOICE NORMAL") || strstr(upper, "MEGAPHONE OFF") || strstr(upper, "MEGAPHONE_OFF")) {
            SampVoiceClient::NotifyLocalVoiceRange(20.0f);
        } else if (strstr(upper, "VOICE SHOUT")) {
            SampVoiceClient::NotifyLocalVoiceRange(35.0f);
        } else if (strstr(upper, "MEGAPHONE ON") || strstr(upper, "MEGAPHONE_ON")) {
            SampVoiceClient::NotifyLocalVoiceRange(65.0f);
        }
    }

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
    if (strcasecmp(name, "null") != 0 && playerId == g_localPlayerId) {
        SAMP_LOGI("RPC_ApplyAnim: pid=%u %s:%s delta=%.1f loop=%d lock=(%d,%d) freeze=%d time=%u ped=%p",
                  playerId, lib, name, fDelta, loop ? 1 : 0, lockX ? 1 : 0, lockY ? 1 : 0, freeze ? 1 : 0, timeMs, ped);
    }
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

    if (!bs.Read(pktId) || !bs.Read(playerId)) return;

    bool hasLR = false, hasUD = false;
    if (!bs.Read(hasLR)) return;
    if (hasLR && !bs.Read(sync.lrAnalog)) return;
    if (!bs.Read(hasUD)) return;
    if (hasUD && !bs.Read(sync.udAnalog)) return;

    if (!bs.Read(sync.keys)) return;
    if (!bs.Read((char *)sync.pos, sizeof(sync.pos))) return;

    float w = 1.0f, x = 0.0f, y = 0.0f, z = 0.0f;
    if (!bs.ReadNormQuat(w, x, y, z)) return;
    sync.quat[0] = w;
    sync.quat[1] = x;
    sync.quat[2] = y;
    sync.quat[3] = z;

    uint8_t hpAr = 0;
    if (!bs.Read(hpAr)) return;
    sync.health = UnpackHealthNibble(hpAr >> 4);
    sync.armour = UnpackHealthNibble(hpAr & 0x0F);

    uint8_t wpnByte = 0;
    if (!bs.Read(wpnByte)) return;
    sync.currentWeapon = wpnByte & 0x3F;
    if (!bs.Read(sync.specialAction)) return;
    if (!bs.ReadVector(sync.moveSpeed[0], sync.moveSpeed[1], sync.moveSpeed[2])) return;

    bool hasSurf = false;
    bs.Read(hasSurf);
    if (hasSurf) {
        bs.Read(sync.surfInfo);
        bs.Read(sync.surfOffsets[0]);
        bs.Read(sync.surfOffsets[1]);
        bs.Read(sync.surfOffsets[2]);
        if (sync.surfInfo == 0) sync.surfInfo = 0xFFFF;
    } else {
        sync.surfInfo = 0xFFFF;
    }

    bool hasAnim = false;
    if (bs.GetNumberOfUnreadBits() >= 1) {
        bs.Read(hasAnim);
        if (hasAnim && bs.GetNumberOfUnreadBits() >= 32) {
            uint16_t animId = 0;
            uint16_t animFlags = 0;
            bs.Read(animId);
            bs.Read(animFlags);
            sync.animId = animId;
            sync.animFlags = animFlags;
        }
    }

    SampWorldPools::ApplyRemoteOnFootSync(playerId, sync, hasAnim);
}

static void HandleIncomingVehicleSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 8) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampInCarSyncData sync{};

    if (!bs.Read(pktId) || !bs.Read(playerId) || !bs.Read(sync.vehicleId) ||
        !bs.Read(sync.lrAnalog) || !bs.Read(sync.udAnalog) || !bs.Read(sync.keys)) return;

    float w = 1.0f, x = 0.0f, y = 0.0f, z = 0.0f;
    if (!bs.ReadNormQuat(w, x, y, z)) return;
    sync.quat[0] = w;
    sync.quat[1] = x;
    sync.quat[2] = y;
    sync.quat[3] = z;

    if (!bs.Read((char *)sync.pos, sizeof(sync.pos))) return;
    if (!bs.ReadVector(sync.moveSpeed[0], sync.moveSpeed[1], sync.moveSpeed[2])) return;

    uint16_t vehHp = 1000;
    if (!bs.Read(vehHp)) return;
    sync.carHealth = (float)vehHp;

    uint8_t hpAr = 0;
    if (!bs.Read(hpAr)) return;
    sync.playerHealth = UnpackHealthNibble(hpAr >> 4);
    sync.playerArmour = UnpackHealthNibble(hpAr & 0x0F);

    uint8_t wpnByte = 0;
    if (!bs.Read(wpnByte)) return;
    sync.currentWeapon = wpnByte & 0x3F;

    // SA-MP 0.3.7 / open.mp server->client ID_VEHICLE_SYNC writes 5 1-bit flags:
    // bSiren, bLandingGear, bHydra (+4B thrust angle), bTrain (+4B speed), bTrailer (+2B trailerId).
    bool bSiren = false, bLandingGear = false, bHydra = false, bTrain = false, bTrailer = false;
    if (bs.Read(bSiren) && bSiren) sync.sirenOn = 1;
    if (bs.Read(bLandingGear) && bLandingGear) sync.landingGearState = 1;
    if (bs.Read(bHydra) && bHydra) {
        uint32_t hydraAngle = 0;
        bs.Read(hydraAngle);
        memcpy(&sync.trainSpeed, &hydraAngle, sizeof(uint32_t));
    }
    if (bs.Read(bTrain) && bTrain) {
        bs.Read(sync.trainSpeed);
    }
    if (bs.Read(bTrailer) && bTrailer) {
        bs.Read(sync.trailerId);
    } else {
        sync.trailerId = 0;
    }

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

static void HandleIncomingTrailerSync(Packet *pkt) {
    if (!pkt || !pkt->data || pkt->length < 3 + sizeof(SampTrailerSyncData)) return;
    RakNet::BitStream bs(pkt->data, pkt->length, false);
    uint8_t pktId = 0;
    uint16_t playerId = 0;
    SampTrailerSyncData sync{};
    bs.Read(pktId);
    bs.Read(playerId);
    bs.Read((char *)&sync, sizeof(sync));
    SampWorldPools::ApplyTrailerSync(sync);
}

static void SendNearbyUnoccupiedSyncIfNeeded(uint32_t nowMs) {
    if (!g_rakClient || !g_connected || !g_spawned) return;
    if (nowMs - g_lastUnoccupiedSentMs < 150) return;
    CPlayerPed *ped = GetLocalPed();
    if (!ped) return;
    const CVector &ppos = ped->GetPosition();
    CVehicle *localVeh = ped->m_nPedFlags.bInVehicle ? ped->m_pMyVehicle : nullptr;

    CVehiclePool &vpool = CPools::GetVehiclePool();
    int size = vpool.GetSize();
    for (int i = 0; i < size; ++i) {
        CVehicle *v = vpool.GetSlot(i);
        if (!v || v->pDriver != nullptr) continue;
        float speedSq = v->m_vecMoveSpeed.MagnitudeSqr();
        if (speedSq < 0.0025f) continue;
        const CVector &vp = v->GetPosition();
        float dx = vp.x - ppos.x, dy = vp.y - ppos.y, dz = vp.z - ppos.z;
        if (dx * dx + dy * dy + dz * dz > 45.0f * 45.0f) continue;
        uint16_t vid = SampWorldPools::FindVehicleId(v);
        if (vid == 0xFFFF) continue;

        uint8_t seatId = 0;
        if (v == localVeh) {
            for (int s = 0; s < 8; ++s) {
                if (v->pPassengers[s] == (CPed *)ped) { seatId = (uint8_t)(s + 1); break; }
            }
        }
        SampUnoccupiedSyncData u{};
        u.vehicleId = vid;
        u.seatId = seatId;
        const CMatrix &m = v->GetMatrix();
        u.roll[0] = m.xx; u.roll[1] = m.yx; u.roll[2] = m.zx;
        u.direction[0] = m.xy; u.direction[1] = m.yy; u.direction[2] = m.zy;
        u.pos[0] = vp.x; u.pos[1] = vp.y; u.pos[2] = vp.z;
        u.moveSpeed[0] = v->m_vecMoveSpeed.x; u.moveSpeed[1] = v->m_vecMoveSpeed.y; u.moveSpeed[2] = v->m_vecMoveSpeed.z;
        u.turnSpeed[0] = v->m_vecTurnSpeed.x; u.turnSpeed[1] = v->m_vecTurnSpeed.y; u.turnSpeed[2] = v->m_vecTurnSpeed.z;
        u.health = v->m_nHealth;

        RakNet::BitStream bs;
        bs.Write((uint8_t)ID_UNOCCUPIED_SYNC);
        bs.Write((const char *)&u, sizeof(u));
        g_rakClient->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
        g_lastUnoccupiedSentMs = nowMs;
        break; // at most 1 unoccupied vehicle per tick
    }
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
    SampWorldPools::ApplyRemoteAimSync(playerId, aim);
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

static void ComputeSha256UpperHex(const uint8_t *data, size_t len, char outHex[65]) {
    static const uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
    };
    uint32_t h[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    auto rotr = [](uint32_t x, uint32_t n) -> uint32_t { return (x >> n) | (x << (32u - n)); };
    auto compress = [&](const uint8_t blk[64]) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = ((uint32_t)blk[i * 4] << 24) | ((uint32_t)blk[i * 4 + 1] << 16) |
                   ((uint32_t)blk[i * 4 + 2] << 8) | (uint32_t)blk[i * 4 + 3];
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            hh = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    };

    uint8_t block[64];
    size_t pos = 0;
    while (len - pos >= 64) {
        compress(data + pos);
        pos += 64;
    }
    size_t rem = len - pos;
    memset(block, 0, sizeof(block));
    if (rem > 0) memcpy(block, data + pos, rem);
    block[rem] = 0x80;
    if (rem >= 56) {
        compress(block);
        memset(block, 0, sizeof(block));
    }
    uint64_t totalBits = (uint64_t)len * 8ull;
    for (int i = 0; i < 8; ++i) {
        block[56 + i] = (uint8_t)((totalBits >> (56 - i * 8)) & 0xFFu);
    }
    compress(block);

    static const char hex[] = "0123456789ABCDEF";
    for (int i = 0; i < 8; ++i) {
        outHex[i * 8 + 0] = hex[(h[i] >> 28) & 0xF];
        outHex[i * 8 + 1] = hex[(h[i] >> 24) & 0xF];
        outHex[i * 8 + 2] = hex[(h[i] >> 20) & 0xF];
        outHex[i * 8 + 3] = hex[(h[i] >> 16) & 0xF];
        outHex[i * 8 + 4] = hex[(h[i] >> 12) & 0xF];
        outHex[i * 8 + 5] = hex[(h[i] >> 8) & 0xF];
        outHex[i * 8 + 6] = hex[(h[i] >> 4) & 0xF];
        outHex[i * 8 + 7] = hex[h[i] & 0xF];
    }
    outHex[64] = '\0';
}

static void SendIntegrityAlert(const IntegrityReport &rep) {
    if (!g_rakClient || g_integrityAlertSent) return;
    g_integrityAlertSent = true;
    const char *detail = (rep.detail[0] != '\0') ? rep.detail : "unknown";
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "/__rlac %08X %u %.40s",
             (unsigned)rep.flags, (unsigned)g_cfg.platformCode, detail);
    uint32_t cmdLen = (uint32_t)strlen(cmd);
    RakNet::BitStream bs;
    bs.Write(cmdLen);
    bs.Write(cmd, cmdLen);
    g_rakClient->RPC(&RPC_ServerCommand, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
    SAMP_LOGW("ClientIntegrity: sent /__rlac flags=0x%08X platform=%u detail='%s'",
              (unsigned)rep.flags, (unsigned)g_cfg.platformCode, detail);
}

static void HandleLauncherAuthChallenge(Packet *pkt) {
    if (!g_rakClient || !pkt || !pkt->data || pkt->length < 6) return;
    if (pkt->data[0] != 251) return;
    uint8_t subOp = pkt->data[1];
    if (subOp != 1 && subOp != 2) return;

    uint32_t nonce = 0;
    memcpy(&nonce, pkt->data + 2, sizeof(nonce));

    // Read cached report from background scanner (zero main-thread blocking).
    const IntegrityReport rep = integrity::GetCachedReport();
    if ((rep.flags & kIntegrityCriticalMask) != 0) {
        SendIntegrityAlert(rep);
        SampOverlay::AddChatMessage(0xFF4444FF, "[Security] Unauthorized modification detected. Disconnecting...");
        if (g_integrityDisconnectAtMs == 0) {
            g_integrityDisconnectAtMs = CTimer::m_snTimeInMillisecondsNonClipped + 1500;
        }
        // Refuse to send a valid /__rlauth or /__rlhb proof when tampered.
        return;
    }

    char secret[48];
    integrity::GetAuthSecret(secret, sizeof(secret));

    char payload[256];
    if (subOp == 1) {
        snprintf(payload, sizeof(payload), "%u|%s|%u|%u|%s%s",
                 (unsigned)nonce, g_cfg.name, (unsigned)g_cfg.platformCode,
                 (unsigned)g_cfg.launchTs, g_cfg.launchSig, secret);
    } else {
        snprintf(payload, sizeof(payload), "HB|%u|%s|%u|%08X|%s",
                 (unsigned)nonce, g_cfg.name, (unsigned)g_cfg.platformCode,
                 (unsigned)rep.flags, secret);
    }

    char clientProof[65];
    ComputeSha256UpperHex((const uint8_t *)payload, strlen(payload), clientProof);
    integrity::SecureZero(secret, sizeof(secret));
    integrity::SecureZero(payload, sizeof(payload));

    // Send response via RPC_ServerCommand (RPC 50) which open.mp LegacyNetwork always
    // delivers to Pawn.RakNet OnIncomingRPC (<= 88 bytes, well under SA-MP's 144-byte cap).
    char cmd[128];
    if (subOp == 1) {
        char sig32[33] = "NONE";
        if (strlen(g_cfg.launchSig) >= 32) {
            memcpy(sig32, g_cfg.launchSig, 32);
            sig32[32] = '\0';
        }
        snprintf(cmd, sizeof(cmd), "/__rlauth %u %u %.32s %.32s",
                 (unsigned)g_cfg.platformCode, (unsigned)g_cfg.launchTs, sig32, clientProof);
    } else {
        snprintf(cmd, sizeof(cmd), "/__rlhb %u %.32s",
                 (unsigned)g_cfg.platformCode, clientProof);
    }

    uint32_t cmdLen = (uint32_t)strlen(cmd);
    RakNet::BitStream bs;
    bs.Write(cmdLen);
    bs.Write(cmd, cmdLen);
    g_rakClient->RPC(&RPC_ServerCommand, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);

    SAMP_LOGI("Packet 251 (op=%u): replied via RPC_ServerCommand (nonce=0x%08X platform=%u ts=%u hasSig=%d)",
              (unsigned)subOp, (unsigned)nonce, (unsigned)g_cfg.platformCode, (unsigned)g_cfg.launchTs,
              strlen(g_cfg.launchSig) >= 32 ? 1 : 0);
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
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrForceSpawnSelection, RPC_OnForceSpawnSelection);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrTogglePlayerSpectating, RPC_OnTogglePlayerSpectating);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrPlayerSpectatePlayer, RPC_OnPlayerSpectatePlayer);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrPlayerSpectateVehicle, RPC_OnPlayerSpectateVehicle);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrAttachCameraToObject, RPC_OnAttachCameraToObject);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrToggleCameraTarget, RPC_OnToggleCameraTarget);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerPos, RPC_OnSetPlayerPos);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerPosFindZ, RPC_OnSetPlayerPosFindZ);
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
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetGravity, RPC_OnSetGravity);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrSetPlayerDrunkLevel, RPC_OnSetPlayerDrunkLevel);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_GameModeRestart, RPC_OnGameModeRestart);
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
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_ScrEditObject, RPC_OnEditObject);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_EditObject, RPC_OnEditObject);
    g_rakClient->RegisterAsRemoteProcedureCall(&RPC_EditAttachedObject, RPC_OnEditAttachedObject);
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

static bool ResolveSampVoiceEntityPos(SampVoiceClient::EntityType type, uint32_t entityId,
                                      float &outX, float &outY, float &outZ) {
    switch (type) {
        case SampVoiceClient::EntityType::Player: {
            if (entityId == (uint32_t)g_localPlayerId) {
                if (CPlayerPed *local = GetLocalPed()) {
                    CVector p = local->GetPosition();
                    outX = p.x; outY = p.y; outZ = p.z;
                    return true;
                }
                return false;
            }
            if (entityId < (uint32_t)SampWorldPools::kMaxPlayers) {
                if (CPed *ped = SampWorldPools::GetRemotePlayerPed((uint16_t)entityId)) {
                    CVector p = ped->GetPosition();
                    outX = p.x; outY = p.y; outZ = p.z;
                    return true;
                }
            }
            return false;
        }
        case SampVoiceClient::EntityType::Vehicle: {
            if (entityId < (uint32_t)SampWorldPools::kMaxVehicles) {
                if (CVehicle *veh = SampWorldPools::GetVehicle((uint16_t)entityId)) {
                    CVector p = veh->GetPosition();
                    outX = p.x; outY = p.y; outZ = p.z;
                    return true;
                }
            }
            return false;
        }
        case SampVoiceClient::EntityType::Object: {
            if (entityId < (uint32_t)SampWorldPools::kMaxObjects) {
                return SampWorldPools::GetObjectPos((uint16_t)entityId, outX, outY, outZ);
            }
            return false;
        }
        default:
            return false;
    }
}

static void OnGameInitOnce() {
    SAMP_LOGI("SampClient::OnGameInitOnce");
    LoadSettingsIni();
    SampOverlay::SetCallbacks(SendDialogResponse, SendChatOrCommand);
    SampOverlay::SetTextDrawClickCallback(SendClickTextDraw);
    SampOverlay::SetPlayerClickCallback(SendClickPlayer);
    SampOverlay::SetObjectEditCallbacks(OnObjectEditUpdate, OnAttachedObjectEditUpdate);
    SampOverlay::SetClassSelectCallback(OnClassSelectAction);
    SampWorldPools::SetPickupCallback(SendPickedUpPickup);
    SampVoiceClient::SetSendControlCallback(SendSampVoiceControl);
    SampVoiceClient::SetEntityPosCallback(ResolveSampVoiceEntityPos);
    SampOverlay::AddChatMessage(0x88CCFFFF, "Hookless SA-MP 0.3.7 Client (Decompiled GTA:SA v2.10)");
}

static void OnGameInitialised() {
    SAMP_LOGI("SampClient::OnGameInitialised: world ready");
    integrity::StartBackgroundScanner();
    DiscordRpc::Init("1582272098888323124");
    ResetDefaultWeaponSkills();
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

    {
        static uint32_t s_lastFwMs = 0;
        uint32_t fwNow = CTimer::m_snTimeInMillisecondsNonClipped;
        if (s_lastFwMs != 0) {
            float dt = (float)(fwNow - s_lastFwMs) * 0.001f;
            FireworkSystem::Update(dt);
            FashionFxSystem::Update(dt);
            CinematicCam::Update(dt);
        }
        s_lastFwMs = fwNow;
    }

    if (!g_rakClient) return;

    uint32_t nowMs = CTimer::m_snTimeInMillisecondsNonClipped;

    // Non-blocking check of background integrity scanner result (zero main-thread stalls)
    if (g_connected) {
        if (g_integrityDisconnectAtMs != 0 && (int32_t)(nowMs - g_integrityDisconnectAtMs) >= 0) {
            g_integrityDisconnectAtMs = 0;
            g_connected = false;
            g_spawned = false;
            g_needReconnect = false;
            g_rakClient->Disconnect(200);
            return;
        }
        if (!g_integrityAlertSent && integrity::IsTampered()) {
            const IntegrityReport rep = integrity::GetCachedReport();
            SendIntegrityAlert(rep);
            SampOverlay::AddChatMessage(0xFF4444FF, "[Security] Unauthorized modification detected. Disconnecting...");
            if (g_integrityDisconnectAtMs == 0) {
                g_integrityDisconnectAtMs = nowMs + 1500;
            }
        }
    }

    if (g_needReconnect && g_cfg.online && (int32_t)(nowMs - g_reconnectAtMs) >= 0) {
        g_needReconnect = false;
        SampVoiceClient::OnDisconnect();
        OmpCefHandshake::Stop();
        SampOverlay::ClearAllTextDraws();
        ResetWorldRpcs();
        ResetDefaultWeaponSkills();
        SampWorldPools::ResetAll();
        RealLifeProtocols::ResetAll();
        g_rakClient->Disconnect(0);
        if (g_cfg.password[0] != '\0') g_rakClient->SetPassword(g_cfg.password);
        bool ok = g_rakClient->Connect(g_cfg.host, (unsigned short)g_cfg.port, 0, 0, 5);
        SAMP_LOGI("Auto-reconnecting to %s:%d -> %s", g_cfg.host, g_cfg.port, ok ? "OK" : "FAILED");
        SampOverlay::AddChatMessage(0x88CCFFFF, "Reconnecting to server...");
    }

    Packet *pkt = nullptr;
    while ((pkt = g_rakClient->Receive()) != nullptr) {
        if (!pkt->data || pkt->length == 0) {
            g_rakClient->DeallocatePacket(pkt);
            continue;
        }
        // Strip leading ID_TIMESTAMP + uint32 timestamp if present
        unsigned char *origData = pkt->data;
        unsigned int origLen = pkt->length;
        if (pkt->data[0] == ID_TIMESTAMP && pkt->length > 5) {
            pkt->data += 5;
            pkt->length -= 5;
        }
        uint8_t id = pkt->data[0];
        switch (id) {
            case ID_AUTH_KEY:
                HandleAuthKey(pkt);
                break;

            case ID_CONNECTION_REQUEST_ACCEPTED: {
                g_connected = true;
                g_integrityAlertSent = false;
                g_lastIntegrityScanMs = 0;
                g_integrityDisconnectAtMs = 0;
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
                SampOverlay::AddChatMessage(0xFFAA44FF, "Server didn't respond. Retrying...");
                ScheduleReconnect(3000);
                break;
            case ID_NO_FREE_INCOMING_CONNECTIONS:
                SAMP_LOGW("RakNet: Server is full (ID_NO_FREE_INCOMING_CONNECTIONS)");
                SampOverlay::AddChatMessage(0xFFAA44FF, "The server is full. Retrying...");
                ScheduleReconnect(3000);
                break;
            case ID_DISCONNECTION_NOTIFICATION:
                SAMP_LOGW("RakNet: Disconnected by server");
                SampOverlay::AddChatMessage(0xFF6666FF, "Server closed the connection.");
                g_connected = false;
                g_spawned = false;
                break;
            case ID_CONNECTION_LOST:
                SAMP_LOGW("RakNet: Connection lost");
                SampOverlay::AddChatMessage(0xFF6666FF, "Lost connection to the server. Reconnecting...");
                ScheduleReconnect(3000);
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
            case ID_TRAILER_SYNC:
                HandleIncomingTrailerSync(pkt);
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
            case 248:
                WeaponSkinSystem::OnWeaponSkinPacket(pkt->data, pkt->length, g_localPlayerId);
                break;
            case 249:
                FireworkSystem::OnFestivalPacket(pkt->data, pkt->length, g_localPlayerId);
                break;
            case 250:
                FashionFxSystem::OnFashionFxPacket(pkt->data, pkt->length, g_localPlayerId);
                break;
            case 251:
                HandleLauncherAuthChallenge(pkt);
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
        pkt->data = origData;
        pkt->length = origLen;
        g_rakClient->DeallocatePacket(pkt);
    }

    if (g_pendingPassengerEnter) {
        g_pendingPassengerEnter = false;
        if (g_spawned && g_serverControllable && !g_cefControlsLocked) {
            TryEnterNearestVehicleAsPassenger();
        }
    }

    if (g_pendingPassengerDriveBy) {
        g_pendingPassengerDriveBy = false;
        if (g_spawned && g_serverControllable && !g_cefControlsLocked) {
            ToggleLocalPassengerDriveBy();
        }
    }

    // Smoothly interpolate all streamed remote players & vehicles
    float frameDt = CTimer::GetTimeStepInSecondsNonClipped();
    if (frameDt < 0.0001f || frameDt > 0.1f) frameDt = 1.0f / 60.0f;
    SampWorldPools::UpdateAll(frameDt);
    TickSpectateAndCamera();
    TickWorldRpcs(g_frameCount);
    RealLifeProtocols::Process();

    // Keep multiplayer weather & time locked to server state (prevents SP weather/clock drift)
    if (g_connected && g_inited) {
        if (g_hasServerWeather &&
            (CWeather::ForcedWeatherType != g_serverWeather ||
             CWeather::OldWeatherType != g_serverWeather ||
             CWeather::NewWeatherType != g_serverWeather)) {
            CWeather::ForceWeatherNow(g_serverWeather);
        }
        if (g_hasServerTime && !IsClockEnabled()) {
            CClock::ms_nGameClockHours = g_serverHour;
            CClock::ms_nGameClockMinutes = g_serverMinute;
            CClock::ms_nGameClockSeconds = 0;
        }
    }

    // Lock GTA player controls whenever an interactive CEF UI or ImGui dialog/chat is focused
    {
        bool wantLock = OmpCefHandshake::HasFocusedBrowser() || SampOverlay::IsInputCaptured();
        if (wantLock != g_cefControlsLocked) {
            g_cefControlsLocked = wantLock;
            if (g_serverControllable && !g_cefControlsLocked) {
                UnlockGameControls();
            } else {
                SampOverlay::ReleaseAllQuickKeys();
                LIB_ClearInputNextUpdate();
                if (CPad *pad = CPad::GetPad(0)) {
                    pad->Clear(false, true);
                    pad->DisablePlayerControls = 0x20;
                }
            }
        }
    }

    // Project 3D nametags & 3D text labels (always gather head positions so 3D voice icon
    // still renders above speaking players even when the server hides default SA-MP nametags).
    SampNametagEntry nametags[64];
    int ntCount = SampWorldPools::GatherNametags(nametags, 64, g_nameTagDrawDist, g_nameTagLOS);
    for (int i = 0; i < ntCount; ++i) {
        nametags[i].showNametag = g_showPlayerTags;
    }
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

    // Detect environmental/local damage + local player death and respawn cleanly
    if (g_spawned) {
        if (CPlayerPed *ped = GetLocalPed()) {
            if (g_drunkLevel > 0) {
                g_drunkLevel--;
            }
            ApplyDrunkVisual(ped);
            float curHp = ped->m_nHealth;
            float curAr = ped->m_nArmour;
            float lostTotal = (g_prevLocalHealth - curHp) + (g_prevLocalArmour - curAr);
            bool hasRecentEnvDamage = ((nowMs - g_lastEnvDamageMs) < 1500);
            if (lostTotal > 0.001f && lostTotal <= 250.0f && !g_wasDead &&
                (hasRecentEnvDamage || ped->m_nPhysicalFlags.bIsInWater)) {
                // Accumulate fractional per-frame damage (fire/drowning at 120-300 FPS) so it never drops
                g_envDmgAccum += lostTotal;
                if (g_envDmgAccum >= 0.5f) {
                    uint8_t envReason = hasRecentEnvDamage ? g_lastEnvDamageWeapon : 53;
                    if (ped->m_nPhysicalFlags.bIsInWater && envReason == 54) envReason = 53;
                    uint16_t issuer = 0xFFFF;
                    if (envReason != 53 && envReason != 54 && envReason != 37 &&
                        (nowMs - g_lastDamageMs) < 1500) {
                        issuer = g_lastDamagerId;
                    }
                    SendGiveTakeDamage(true, issuer, g_envDmgAccum, envReason, 3);
                    g_envDmgAccum = 0.0f;
                }
            } else if (lostTotal < -0.5f || lostTotal > 250.0f) {
                g_envDmgAccum = 0.0f;
            }
            g_prevLocalHealth = curHp;
            g_prevLocalArmour = curAr;

            if (!g_wasDead && ped->m_nHealth <= 0.0f) {
                g_wasDead = true;
                g_deathFrame = g_frameCount;
                g_deathMs = nowMs;
                g_envDmgAccum = 0.0f;
                g_rawLatchedKeys = 0;
                g_rawHeldKeys = 0;
                SampOverlay::ReleaseAllQuickKeys();
                // Drop local player into death pose & lock controls so dead players cannot keep
                // standing/attacking as "zombies" during the 3.5s respawn delay.
                if (!ped->m_nPedFlags.bInVehicle) {
                    ped->m_nPedFlags.bIsDucking = 0;
                    SampWorldPools::ApplyPlayerAnimation(ped, "PED", "KO_shot_front", 4.0f, false, false, false, true, 0);
                }
                if (CPad *pad = CPad::GetPad(0)) {
                    pad->Clear(false, true);
                    pad->DisablePlayerControls = 1;
                }
                bool recentAttacker = (g_lastDamagerId != 0xFFFF && (nowMs - g_lastDamageMs) < 10000);
                SendDeathRpc(recentAttacker ? g_lastDamageReason : 255,
                             recentAttacker ? g_lastDamagerId : 0xFFFF);
                g_lastDamagerId = 0xFFFF;
                g_lastDamageReason = 255;
                SampOverlay::AddChatMessage(0xFF6666FF, "* You died — respawning...");
            } else if (g_wasDead && (nowMs - g_deathMs) >= 3500) {
                if (g_hasSpawnInfo) {
                    g_wasDead = false;
                    PerformLocalSpawn();
                } else if (g_rakClient) {
                    // Keep g_wasDead=true so we never spam duplicate fake suicide RPC_Death packets
                    g_deathMs = nowMs;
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
    stats.money = CWorld::Players[0].Score;
    if (CPlayerPed *ped = GetLocalPed()) {
        CVector p = ped->GetPosition();
        stats.posX = p.x;
        stats.posY = p.y;
        stats.posZ = p.z;
        SampVoiceClient::SetLocalPlayerId(g_localPlayerId);
        SampVoiceClient::UpdateListener(p.x, p.y, p.z);
    }
    SampOverlay::UpdateStats(stats);
    DiscordRpc::Update(g_connected, g_spawned, g_cfg.name, g_localPlayerId,
                       g_hostName, stats.remotePlayers);

    // Send On-Foot / In-Car / Passenger / Spectator / Aim / Bullet / Stats / Weapons / Interior sync
    if (g_isSpectating && g_connected) {
        if ((nowMs - g_lastSyncSentMs) >= g_onFootSendRateMs) {
            g_lastSyncSentMs = nowMs;
            SendSpectatorSync();
        }
    } else if (g_spawned) {
        CPlayerPed *syncPed = GetLocalPed();
        bool inVeh = (syncPed && syncPed->m_nPedFlags.bInVehicle && syncPed->m_pMyVehicle);
        // Latch rising-edge melee attack presses (e.g. quick mobile Katana taps) so they are
        // never missed between OnFootSync intervals.
        static bool s_prevMeleeDown = false;
        bool meleeDownNow = false;
        if (syncPed && !inVeh && syncPed->IsAlive()) {
            CWeapon *w = syncPed->GetWeapon();
            uint8_t wt = w ? (uint8_t)w->m_eWeaponType : 0;
            if (wt <= 15) {
                if (CPad *pad = CPad::GetPad(0)) {
                    meleeDownNow = (!pad->DisablePlayerControls && pad->GetMeleeAttack() != 0);
                }
            }
        }
        if (meleeDownNow && !s_prevMeleeDown) {
            g_rawLatchedKeys |= 4;
        }
        s_prevMeleeDown = meleeDownNow;

        // Process FiveM knife BEFORE SendLocalSync so the first outgoing packet already carries
        // KNIFE:knife_1/knife_3 instead of idle_stance (prevents remote fallback anim stutter).
        CheckAndProcessFiveMKnife(nowMs);
        CheckAndProcessLocalMeleeGive(nowMs);

        uint32_t rateMs = inVeh ? g_inCarSendRateMs : g_onFootSendRateMs;
        // Boost OnFootSync to 40Hz (25ms) during active melee PvP for razor-sharp spacing & sidesteps
        if (!inVeh && (meleeDownNow || (nowMs - g_lastMeleeSwingActionMs) < 900) && rateMs > 25) {
            rateMs = 25;
        }
        if ((nowMs - g_lastSyncSentMs) >= rateMs || g_rawLatchedKeys != 0 || g_pendingExKey != 0) {
            g_lastSyncSentMs = nowMs;
            SendLocalSync();
        }
        uint32_t aimRateMs = ((g_lastOnFootKeys & (4 | 128)) != 0 || (g_rawHeldKeys & 4) != 0)
                                 ? g_firingSendRateMs
                                 : 100;
        if ((nowMs - g_lastAimSentMs) >= aimRateMs) {
            g_lastAimSentMs = nowMs;
            SendAimSync();
        }
        SendNearbyUnoccupiedSyncIfNeeded(nowMs);
        SendCameraTargetIfNeeded(nowMs);
        CheckPauseMapWaypoint();
        SendStatsUpdateIfNeeded(nowMs);
        SendWeaponsUpdateIfNeeded(nowMs);
        CheckInteriorSync();
    }
}

static void OnRenderWorld() {
    SampWorldPools::Render3D();
    RealLifeProtocols::Render3D();
    FireworkSystem::Render3D();
    FashionFxSystem::Render3D();
}

static void OnRender2D() {
    OmpCefHandshake::SetGameMenuActive(gMobileMenu.IsActive() || gMobileMenu.DisplayingMap || gMobileMenu.isMapMode);
    SampOverlay::Render(RsGlobal.screenWidth, RsGlobal.screenHeight);
}

static bool OnTouchEvent(int actionType, int pointerId, int x, int y) {
    return SampOverlay::OnTouch(actionType, pointerId, x, y);
}

static void OnGameShutdown() {
    SAMP_LOGI("SampClient::OnGameShutdown: cleaning up world pools, overlay & RakNet");
    integrity::StopBackgroundScanner();
    DiscordRpc::Shutdown();
    SampVoiceClient::OnDisconnect();
    OmpCefHandshake::Stop();
    SampOverlay::ClearAllTextDraws();
    SampOverlay::Shutdown();
    ResetWorldRpcs();
    SampWorldPools::ResetAll();
    RealLifeProtocols::ResetAll();
    FireworkSystem::Shutdown();
    FashionFxSystem::Shutdown();
    WeaponSkinSystem::Shutdown();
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

static bool OnRenderPed(void *ped) {
    bool replaced = RealLifeProtocols::OnRenderPed(ped);
    SampWorldPools::RenderAttachedObjectsForPed(reinterpret_cast<CPed *>(ped));
    return replaced;
}

static bool OnRenderPedShadow(void *ped) {
    return RealLifeProtocols::OnRenderPedShadow(ped);
}

static int GetConfiguredMaxFps() {
    return g_cfg.fpsLimit;
}

void RegisterClientHooks() {
    SampEngineHooks &h = SampGetEngineHooks();
    h.get_max_fps = GetConfiguredMaxFps;
    h.on_game_init_once = OnGameInitOnce;
    h.on_game_initialised = OnGameInitialised;
    h.on_game_process = OnGameProcess;
    h.on_render_world = OnRenderWorld;
    h.on_render_2d = OnRender2D;
    h.on_render_radar_gang_overlay = SampWorldPools::RenderGangZones;
    h.on_render_ped = OnRenderPed;
    h.on_render_ped_shadow = OnRenderPedShadow;
    h.on_render_weapon = WeaponSkinSystem::OnRenderWeapon;
    h.on_pre_render_object = SampWorldPools::OnPreRenderObject;
    h.on_post_render_object = SampWorldPools::OnPostRenderObject;
    h.on_touch_event = OnTouchEvent;
    h.on_pause_menu_request = []() -> bool {
        SampPauseMenu::Open();
        return true;
    };
    h.get_mobile_icon_texture = SampOverlay::GetMobileIconTexture;
    h.get_loading_screen_texture = SampOverlay::GetLoadingScreenTexture;
    h.on_game_shutdown = OnGameShutdown;
    h.on_bullet_impact = OnBulletImpact;
    h.on_ped_damage = OnPedDamage;
    h.on_vehicle_tire_burst = OnVehicleTireBurst;
    SampWorldPools::SetRemoteMeleeHitCallback(OnRemoteMeleeHitLocal);
}

void OnRawKey(int vkCode, bool pressed) {
    uint16_t mask = 0;
    switch (vkCode) {
    case 0x09: mask = 1; break;     // TAB -> KEY_ACTION
    case 'C':
    case 0x14: mask = 2; break;     // C / CapsLock -> KEY_CROUCH / KEY_HORN
    case 0x11: mask = 4; break;     // Ctrl -> KEY_FIRE
    case 0x20: mask = 8; break;     // Space -> KEY_SPRINT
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
        else if (vkCode == 'H') {
            g_pendingExKey = 3; // KEY_CTRL_BACK
            g_pendingPassengerDriveBy = true; // H -> SA-MP Passenger Drive-By toggle
        }
        else if (vkCode == 'G') g_pendingPassengerEnter = true; // G -> SA-MP Enter Vehicle as Passenger
    }
}

uint16_t GetLocalPlayerId() {
    return g_localPlayerId;
}

uint8_t GetLocalPlayerTeam() {
    return g_localTeam;
}

void SetLocalPlayerTeam(uint8_t team) {
    g_localTeam = team;
}

}  // namespace samp

// Automatically register hookless SA-MP client callbacks when libGTASA.so loads.
__attribute__((constructor)) static void SampClientAutoRegister() {
    samp::RegisterClientHooks();
}
