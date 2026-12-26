// The functions are defined in the DWARF's order (their decl_lines), which also gives the original's function order:
// clang places a function where the module first mentions it, so FireFromCar (defined right after Fire) pulls
// FireInstantHitFromCar up with it, and Fire's switch has the shotgun case first (its FireInstantHit call, merged
// with the sniper case's into one line-0 call, is the first mention: lines 309-319 have no code, and the pistol
// case's end at 349 leaves no room for it before the rocket case at 356).
// How the harder functions were settled, from the registers and the line table's columns:
// - Fire: FireSniper and FireM16_1stPerson get `(CPed *)pEntity`, not pThisPed (the original passes r8, pEntity's
//   register); with that the entry's registers (this in r9, pEntity in r8, pThisPed in r11) follow.
// - FireInstantHit: TargetWeaponRangeMultiplier gets pThisPed as pOwner in the IK and camera branches (the original
//   tests a second phi of pThisPed's values, r8, for NULL in both inlined copies: the CPed * to CEntity * cast gets a
//   phi of its own); the skip-aim bone index reads `((CPed *)pEntity)->m_aPedFrames` (r5); the water test's player
//   half allows STATUS_PLAYER_REMOTE too (the same `orr ..., lsr #3; cmp #8` as the vehicle branch's status test, at
//   the || column); the IK branch's aim test is `GetPlayerData() && fAccuracy != 0.0f` (the other order puts the
//   else-if's constants after the if's in the literal pool); the target's speed is read as `m_vecMoveSpeed` (the
//   `GetMoveSpeed()` inline's dangling `this` dbg.value turns the water test's cbz into cmp/beq).
// - Fire's grenade force clamp is `MAX` then `if (fForce > 1.0f) fForce = 1.0f;` (fForce's location list ends with
//   the constant 1.0, as in the original). FireInstantHit: fAccuracy/pThisPed/pUseGunTask are declared with their
//   null values and the if has no else; both `CVector vecRight, vecUp;` pairs are declared in that order (frame
//   offsets); bDoGunFlash starts true and is cleared; the gun-shell switch starts with the AK case (its static counter
//   is declared at 1177, 7 lines after the switch), then the Uzi case, pistols, shotguns.
#include "Weapon.h"
#ifdef SAMP_BUILD
#include "samp_engine_hooks.h"
#endif
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "BulletInfo.h"
#include "explosion.h"
#include "ProjectileInfo.h"
#include "ShotInfo.h"
#include "WeaponEffects.h"
#include "WeaponInfo.h"
#include "../Audio/AEPedWeaponAudioEntity.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Control/pickups.h"
#include "../Control/script.h"
#include "../Core/Camera.h"
#include "../Core/Crime.h"
#include "../Core/localisation.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Haptics.h"
#include "../Core/Pools.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskTypes.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/birds.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Automobile.h"
#include "../skeleton/skeleton.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/Vehicle.h"
#include "../Objects/ObjectData.h"
#include "../Renderer/glass.h"
#include "../Core/LoadMonitor.h"
#include "../Core/ModelIds.h"

// name ours, not the original's (unconfirmed)
#define WEAPON_MAX_AMMO 99999  // the most ammo a weapon holds
#define WEAPON_UNLIMITED_AMMO 25000  // a non-player's total at least this big isn't used up
#define CAMERA_FIRING_RATE_MS 1100  // the camera's time between photos
#define VEHICLE_WEAPON_FIRING_RATE_MS 1000
#define HS_MISSILE_LOCK_ON_TIME_MS 1500  // how long a heat-seeking target is held before it locks on
#define MAX_SHOTGUN_PELLETS 15  // the pellet lines a shotgun blast tests
#define AIM_NO_TARGET_DIST 10000.0f  // the auto-aims' best distance before a target is found
#define AIM_TARGET_FOUND_DIST 9000.0f  // below this, the auto-aims found one
#define FIRED_PAD_SHAKE_DURATION 240  // CPad::StartShake_Distance's duration and frequency after a shot
#define FIRED_PAD_SHAKE_FREQUENCY 128
// CVehicle::FireFixedMachineGuns
#define FIXED_GUNS_CLIP_SIZE 20
#define FIXED_GUNS_RELOAD_TIME_MS 1400
#define FIXED_GUNS_FIRING_RATE_MS 150
#define FIXED_GUNS_RANGE 60.0f
#define FIXED_GUNS_DAMAGE 15

float CWeapon::ms_fExtinguisherAimAngle = -0.34906587f;
float fPlayerAimScale = 0.75f;
float fPlayerAimScaleDist = 5.0f;
float fPlayerAimRotRate = 0.0062831854f;
float SHOTGUN_SPREAD_RATE = 0.05f;
int SHOTGUN_NUM_PELLETS = 15;
int SPAS_NUM_PELLETS = 8;
float PELLET_COL_SCALE_RATIO_MULT = 1.3f;
float fReloadAnimSampleFraction[5] = {0.5f, 0.7f, 0.75f, 0.75f, 0.7f};

bool CWeapon::ms_bPhotographHasBeenTaken;
bool CWeapon::ms_bTakePhoto;
int CWeapon::m_nTakePhotoFrames;
CColModel CWeapon::ms_PelletTestCol;

CWeapon::CWeapon(eWeaponType WeaponType, int32 nAmmoTotal)
{
    m_eWeaponType = WeaponType;
    m_eState = WEAPONSTATE_READY;
    m_nAmmoTotal = MIN(nAmmoTotal, WEAPON_MAX_AMMO);
    m_nAmmoInClip = 0;
    Reload(NULL);
    m_nTimer = 0;
    SetFirstPersonWeaponMode(false);
    m_pWeaponFxSys = NULL;
    m_bDontPlaceInHand = false;
}

void CWeapon::InitialiseWeapons()
{
    CWeaponInfo::Initialise();
    CShotInfo::Initialise();
    CExplosion::Initialise();
    CProjectileInfo::Initialise();
    CBulletInfo::Initialise();
    ms_bPhotographHasBeenTaken = false;
    ms_bTakePhoto = false;
}

void CWeapon::ShutdownWeapons()
{
    CWeaponInfo::Shutdown();
    CShotInfo::Shutdown();
    CExplosion::Shutdown();
    CProjectileInfo::Shutdown();
    CBulletInfo::Shutdown();

    ms_PelletTestCol.RemoveCollisionVolumes();
}

void CWeapon::UpdateWeapons()
{
    CShotInfo::Update();
    CExplosion::Update();
    CProjectileInfo::Update();
    CBulletInfo::Update();
}

void CWeapon::Initialise(eWeaponType WeaponType, int32 nAmmoTotal, CPed *pOwnerPed)
{
    m_eWeaponType = WeaponType;
    m_eState = WEAPONSTATE_READY;
    m_nAmmoTotal = MIN(nAmmoTotal, WEAPON_MAX_AMMO);
    m_nAmmoInClip = 0;
    Reload(pOwnerPed);
    m_nTimer = 0;

    int32 id = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
    int32 id2 = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();
    if (id != -1)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id);
        pModelInfo->AddRef();
    }
    if (id2 != -1)
    {
        // the original looks the model up again and leaves pModelInfo unused (no location in the DWARF)
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id2);
        CModelInfo::GetModelInfo(id2)->AddRef();
    }

    m_pWeaponFxSys = NULL;
    m_bDontPlaceInHand = false;
}

void CWeapon::Shutdown()
{
    int32 id = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
    if (id != -1)
        CModelInfo::GetModelInfo(id)->RemoveRef();
    id = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();
    if (id != -1)
        CModelInfo::GetModelInfo(id)->RemoveRef();

    m_eWeaponType = WEAPONTYPE_UNARMED;
    m_eState = WEAPONSTATE_READY;
    m_nAmmoInClip = 0;
    m_nAmmoTotal = 0;
    m_nTimer = 0;
}

bool CWeapon::Fire(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt,
                   CVector *pTargetPosn, CVector *pAltPosn)
{
    bool bWeaponFired;
    bool bUseTimer = true;
    CVector offset(0.0f, 0.0f, 0.6f);
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CPed *pThisPed = NULL;

    if (pEntity && pEntity->GetIsTypePed())
    {
        pThisPed = (CPed *)pEntity;
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, pThisPed->GetWeaponSkill(m_eWeaponType));
    }

    if (pStartPosn == NULL)
    {
        offset = pEntity->GetMatrix() * offset;
        pStartPosn = &offset;
        pBarrelPosn = &offset;
    }

    if (m_bFirstPersonWeaponModeSelected)
    {
        float fShotHeading = pEntity->GetHeading() * 180.0f / PI;
        pStartPosn->x -= sinf(fShotHeading * 0.017453216f) * 0.15f;
        pStartPosn->y += cosf(fShotHeading * 0.017453216f) * 0.15f;
    }

    if (m_eState != WEAPONSTATE_READY && m_eState != WEAPONSTATE_FIRING)
        return false;

    if (m_nAmmoInClip <= 0)
    {
        if (m_nAmmoTotal <= 0)
            return false;
        Reload(NULL);
    }

    bWeaponFired = true;
    switch (m_eWeaponType)
    {
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
        bWeaponFired = FireInstantHit(pEntity, pStartPosn, pBarrelPosn, pTargetEnt, pTargetPosn, pAltPosn, false, true);
        break;
    case WEAPONTYPE_SNIPERRIFLE:

        if (pThisPed && pThisPed->GetPedType() == PEDTYPE_PLAYER1 &&
            TheCamera.PlayerWeaponMode.Mode == CCam::MODE_SNIPER)
            bWeaponFired = FireSniper((CPed *)pEntity, pTargetEnt, pTargetPosn);
        else
            bWeaponFired = FireInstantHit(pEntity, pStartPosn, pBarrelPosn, pTargetEnt, pTargetPosn, NULL, false, true);
        break;
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_MINIGUN:
        if (pThisPed && pThisPed->GetPedType() == PEDTYPE_PLAYER1 &&
            (TheCamera.PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON ||
             TheCamera.PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON))
            bWeaponFired = FireM16_1stPerson((CPed *)pEntity);
        else
        {
            bWeaponFired =
                FireInstantHit(pEntity, pStartPosn, pBarrelPosn, pTargetEnt, pTargetPosn, pAltPosn, false, true);
            if (pThisPed &&
                (!pThisPed->m_nPedFlags.bInVehicle || (pThisPed->GetPedIntelligence()->GetTaskActive() &&
                                                       pThisPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
                                                           CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)))
                bUseTimer = false;
        }
        break;
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
        if (pEntity->GetIsTypePed() && (pTargetEnt || pTargetPosn))
        {
            CVector vecDiff;
            if (pTargetEnt)
                vecDiff = pTargetEnt->GetPosition() - pEntity->GetPosition();
            else
                vecDiff = *pTargetPosn - pEntity->GetPosition();

            if (vecDiff.Magnitude() > 8.0f || ((CPed *)pEntity)->IsPlayer())
                bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn, 0.0f);
            else
                bWeaponFired = false;
        }
        else
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn, 0.0f);
        break;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_TEARGAS:
    case WEAPONTYPE_MOLOTOV:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        if (pTargetPosn)
        {
            CVector vecDiff = *pTargetPosn - pEntity->GetPosition();
            float fForce = (vecDiff.Magnitude() - 10.0f) * 0.1f;
            // clang-format off
            if (fForce < 0.2f) fForce = 0.2f;
            if (fForce > 1.0f) fForce = 1.0f;
            // clang-format on
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn, fForce);
        }
        else if (pEntity == FindPlayerPed(-1))
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, NULL,
                                          ((CPed *)pEntity)->GetPlayerData()->m_fAttackButtonCounter / 26.666666f);
        else
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, NULL, 0.3f);
        break;
    case WEAPONTYPE_FLAMETHROWER:
    case WEAPONTYPE_SPRAYCAN:
    case WEAPONTYPE_EXTINGUISHER:
        bWeaponFired = FireAreaEffect(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn);
        bUseTimer = false;
        break;
    case WEAPONTYPE_DETONATOR:
        CWorld::UseDetonator(pEntity);
        m_nAmmoInClip = m_nAmmoTotal = 1;
        break;
    case WEAPONTYPE_CAMERA:
        bWeaponFired = TakePhotograph(pEntity, pBarrelPosn);
        break;
    default:
        break;
    }

    if (bWeaponFired)
    {
        bool bPlayerFired = false;

        if (pEntity->GetIsTypePed())
        {
            if (m_eWeaponType != WEAPONTYPE_CAMERA)
            {
                ((CPed *)pEntity)->m_nPedFlags.bFiringWeapon = true;

                if (((CPed *)pEntity)->IsPlayer())
                {
                    bPlayerFired = true;
                    switch (m_eWeaponType)
                    {
                    case WEAPONTYPE_SHOTGUN:
                    case WEAPONTYPE_SAWNOFF_SHOTGUN:
                    case WEAPONTYPE_SPAS12_SHOTGUN:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_SHOTGUN);
                        break;
                    case WEAPONTYPE_COUNTRYRIFLE:
                    case WEAPONTYPE_SNIPERRIFLE:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_RIFLE);
                        break;
                    case WEAPONTYPE_PISTOL:
                    case WEAPONTYPE_PISTOL_SILENCED:
                    case WEAPONTYPE_DESERT_EAGLE:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_PISTOL);
                        break;
                    case WEAPONTYPE_MICRO_UZI:
                    case WEAPONTYPE_TEC9:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_SMG);
                        break;
                    case WEAPONTYPE_AK47:
                    case WEAPONTYPE_M4:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_ASSAULT_RIFLE);
                        break;
                    case WEAPONTYPE_ROCKETLAUNCHER:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_ROCKETLAUNCHER);
                        break;
                    case WEAPONTYPE_MINIGUN:
                        CHaptics::StartContinuousEffect(2, HAPTIC_EFFECT_MINIGUN);
                        break;
                    case WEAPONTYPE_FLAMETHROWER:
                        CHaptics::StartContinuousEffect(2, HAPTIC_EFFECT_FLAMETHROWER);
                        break;
                    case WEAPONTYPE_MP5:
                        CHaptics::PlayEffect(2, HAPTIC_EFFECT_MP5);
                        break;
                    default:
                        break;
                    }
                }
            }

            ((CPed *)pEntity)->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE);

            if (bPlayerFired && pTargetEnt && pTargetEnt->GetIsTypePed() && m_eWeaponType != WEAPONTYPE_PISTOL_SILENCED)

                ((CPed *)pEntity)->Say(CONTEXT_GLOBAL_SHOOT, 200, 1.0f, false, false, false);
        }

        if (m_eWeaponType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
        {
            ((CPed *)pEntity)->GiveWeapon(WEAPONTYPE_DETONATOR, 1, true);
            if (((CPed *)pEntity)
                    ->m_WeaponSlots[((CPed *)pEntity)->GetWeaponSlot(WEAPONTYPE_REMOTE_SATCHEL_CHARGE)]
                    .m_nAmmoTotal <= 1)
            {
                ((CPed *)pEntity)->m_WeaponSlots[((CPed *)pEntity)->GetWeaponSlot(WEAPONTYPE_DETONATOR)].m_eState =
                    WEAPONSTATE_READY;
                ((CPed *)pEntity)->SetCurrentWeapon(WEAPONTYPE_DETONATOR);
            }
        }

        if (bPlayerFired)
        {
            switch (m_eWeaponType)
            {
            case WEAPONTYPE_PISTOL:
            case WEAPONTYPE_PISTOL_SILENCED:
            case WEAPONTYPE_DESERT_EAGLE:
            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_SAWNOFF_SHOTGUN:
            case WEAPONTYPE_SPAS12_SHOTGUN:
            case WEAPONTYPE_MICRO_UZI:
            case WEAPONTYPE_MP5:
            case WEAPONTYPE_AK47:
            case WEAPONTYPE_M4:
            case WEAPONTYPE_TEC9:
            case WEAPONTYPE_COUNTRYRIFLE:
            case WEAPONTYPE_SNIPERRIFLE:
            case WEAPONTYPE_MINIGUN:
                CStats::IncrementStat(ROUNDS_FIRED, 1.0f);
                break;
            case WEAPONTYPE_GRENADE:
            case WEAPONTYPE_MOLOTOV:
            case WEAPONTYPE_ROCKET:
            case WEAPONTYPE_ROCKETLAUNCHER:
            case WEAPONTYPE_ROCKETLAUNCHER_HS:
            case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
            case WEAPONTYPE_DETONATOR:
                CStats::IncrementStat(EXPLOSIVES_USED, 1.0f);
                break;
            default:
                break;
            }
        }

        if (!CCheat::IsCheatActive(CCheat::AMMO_CHEAT))
        {
            if (m_nAmmoInClip > 0)
                m_nAmmoInClip--;
            if (m_nAmmoTotal > 0 && (m_nAmmoTotal < WEAPON_UNLIMITED_AMMO || bPlayerFired))
                if (!bPlayerFired || CStats::GetPercentageProgress() < 100.0f || m_eWeaponType == WEAPONTYPE_DETONATOR)
                    m_nAmmoTotal--;
        }

        m_eState = WEAPONSTATE_FIRING;

        if (m_nAmmoInClip == 0)
        {
            if (m_nAmmoTotal == 0)
            {
                if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
                    CPad::GetPad(0)->Clear(false, true);
                return true;
            }
            m_eState = WEAPONSTATE_RELOADING;
            m_nTimer = CTimer::GetTimeInMilliseconds() + pWeaponInfo->GetWeaponReloadTime();
            if (FindPlayerPed(-1) == pEntity && CWorld::Players[CWorld::PlayerInFocus].FastReload)
                m_nTimer = CTimer::GetTimeInMilliseconds() + pWeaponInfo->GetWeaponReloadTime() / 4;
            return true;
        }

        if (bUseTimer)
        {
            if (m_eWeaponType == WEAPONTYPE_CAMERA)
                m_nTimer = CTimer::GetTimeInMilliseconds() + CAMERA_FIRING_RATE_MS;
            else
                m_nTimer = CTimer::GetTimeInMilliseconds() + pWeaponInfo->GetWeaponFiringRate();
        }
        else
            m_nTimer = CTimer::GetTimeInMilliseconds();
    }

    if (m_eWeaponType == WEAPONTYPE_UNARMED || m_eWeaponType == WEAPONTYPE_BASEBALLBAT)
        return true;
    return bWeaponFired;
}

bool CWeapon::FireFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes)
{
    if (m_eState != WEAPONSTATE_READY && m_eState != WEAPONSTATE_FIRING)
        return false;

    bool bWeaponFired = true;  // unused: the DWARF's (always true), declared between the two early returns
    if (m_nAmmoInClip <= 0)
        return false;

    FireInstantHitFromCar(pVehicle, LeftIsTrue_FalseIsRight, RightIsTrue_ForceForBikes);

    if (pVehicle->pDriver)
        pVehicle->pDriver->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE);

    if (FindPlayerVehicle(-1, false) == pVehicle)
        CHaptics::PlayEffect(2, HAPTIC_EFFECT_VEHICLE_GUN);

    if (!CCheat::IsCheatActive(CCheat::AMMO_CHEAT))
    {
        if (m_nAmmoInClip > 0)
            m_nAmmoInClip--;
        if (m_nAmmoTotal > 0 && m_nAmmoTotal < WEAPON_UNLIMITED_AMMO &&
            (pVehicle->GetStatus() != STATUS_PLAYER || CStats::GetPercentageProgress() < 100.0f))
            m_nAmmoTotal--;
    }

    m_eState = WEAPONSTATE_FIRING;
    if (m_nAmmoInClip == 0)
    {
        if (m_nAmmoTotal == 0)
            return true;
        m_eState = WEAPONSTATE_RELOADING;
        m_nTimer = CTimer::GetTimeInMilliseconds() +
                   CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetWeaponReloadTime();
        return true;
    }
    m_nTimer = CTimer::GetTimeInMilliseconds() + VEHICLE_WEAPON_FIRING_RATE_MS;
    return true;
}

bool CWeapon::FireInstantHit(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt,
                             CVector *pTargetPosn, CVector *pAltPosn, bool bCrossHairGun, bool bCreateGunFx)
{
    CWeaponInfo *pWeaponInfo;
    if (pEntity && pEntity->GetIsTypePed())
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, ((CPed *)pEntity)->GetWeaponSkill(m_eWeaponType));
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    CVector vecShotVector(0.0f, 0.0f, 0.0f);
    CVector vecShotOrigin;
    CVector vecShotGunBarrel = *pBarrelPosn;
    CVector fxShotVector;
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;

    vecShotOrigin = *pStartPosn;
    if (pAltPosn)
        vecShotOrigin = *pAltPosn;

    float fAccuracy = 0.0f;
    CPed *pThisPed = NULL;
    CTaskSimpleUseGun *pUseGunTask = NULL;
    if (pEntity->GetIsTypePed())
    {
        pThisPed = (CPed *)pEntity;
        fAccuracy = 100.0f - pThisPed->m_nShootingAccuracy;
        fAccuracy /= pWeaponInfo->GetAccuracy();
        if (pThisPed->GetPlayerData() && pThisPed->m_nPedFlags.bIsDucking)
            fAccuracy *= 0.5f;
        pUseGunTask = pThisPed->GetPedIntelligence()->GetTaskUseGun();
    }

    if (m_eWeaponType == WEAPONTYPE_SHOTGUN || m_eWeaponType == WEAPONTYPE_SAWNOFF_SHOTGUN ||
        m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN)
    {
        CWorld::fWeaponSpreadRate = SHOTGUN_SPREAD_RATE / pWeaponInfo->GetAccuracy();
        fAccuracy = 0.0f;
    }

    if (pUseGunTask && pUseGunTask->GetSkipAim())
    {
        vecShotVector = CVector(pWeaponInfo->GetWeaponRange(), 0.0f, 0.0f);

        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pEntity->m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, ((CPed *)pEntity)->m_aPedFrames[PED_HANDR]->boneTag);
        RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;

        RwV3dTransformPoints(&vecShotVector, &vecShotVector, 1, pMatrix);

        fxShotVector = vecShotVector - vecShotOrigin;
        fxShotVector.Normalise();

        if (pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle())
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;

        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }
    else if (pThisPed && (pTargetEnt || pTargetPosn) &&
             (pThisPed->m_ik.IsFlagSet(PEDIK_GUN_REACHED_TARGET) || bCrossHairGun))
    {
        if (pTargetPosn)
            vecShotVector = *pTargetPosn;
        else if (pTargetEnt->GetIsTypePed())
        {
            if (pThisPed->GetPlayerData())
            {
                vecShotVector = pThisPed->GetPlayerData()->m_vecTargetBoneOffset;
                ((CPed *)pTargetEnt)
                    ->GetTransformedBonePosition(vecShotVector, pThisPed->GetPlayerData()->m_nTargetBone, false);
            }
            else
                ((CPed *)pTargetEnt)->GetBonePosition(vecShotVector, BONETAG_SPINE1, false);
        }
        else if (pTargetEnt->GetIsTypeVehicle() && CVehicle::GetTappedGasTankVehicle() == pTargetEnt)
            vecShotVector = ((CVehicle *)pTargetEnt)->GetGasTankPosition();
        else
            vecShotVector = pTargetEnt->GetPosition();

        vecShotVector -= vecShotOrigin;
        float fShotLength = MAX(vecShotVector.Magnitude(), 0.01f);
        vecShotVector /= fShotLength;
        fxShotVector = vecShotVector;

        float WeaponRange = pWeaponInfo->GetWeaponRange();
        WeaponRange *= TargetWeaponRangeMultiplier(pTargetEnt, pThisPed);
        vecShotVector *= WeaponRange;

        vecShotVector += vecShotOrigin;

        if (pThisPed->GetPlayerData() && fAccuracy != 0.0f)
        {
            fAccuracy *= MIN(1.0f, fPlayerAimScaleDist / pWeaponInfo->GetWeaponRange());
            fAccuracy *= fPlayerAimScale * pThisPed->GetPlayerData()->m_fAttackButtonCounter;

            fAccuracy = CGeneral::GetRandomNumberInRange(CMaths::Min(0.2f, fAccuracy * 0.5f), fAccuracy);

            CVector vecRight, vecUp;
            if (TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON ||
                TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
            {
                vecUp = TheCamera.Cams[0].Up;
                vecRight = CrossProduct(TheCamera.Cams[0].Front, vecUp);
                vecRight.Normalise();
            }
            else
            {
                vecRight = CrossProduct(vecShotVector, CVector(0.0f, 0.0f, 1.0f));
                vecRight.Normalise();
                vecUp = CrossProduct(vecRight, vecShotVector);
                vecUp.Normalise();
            }

            vecShotVector += fAccuracy * vecRight * CMaths::Sin(CTimer::GetTimeInMilliseconds() * fPlayerAimRotRate);
            vecShotVector += fAccuracy * vecUp * CMaths::Cos(CTimer::GetTimeInMilliseconds() * fPlayerAimRotRate);

            pThisPed->GetPlayerData()->m_fAttackButtonCounter += pWeaponInfo->GetWeaponDamage() / 25.0f;
        }
        else if (fAccuracy > 0.0f)
        {
            if (pTargetEnt && pTargetEnt->GetIsTypePed() && ((CPed *)pTargetEnt)->IsPlayer())
                fAccuracy *= 0.8f + 0.3f * MIN(((CPed *)pTargetEnt)->m_vecMoveSpeed.Magnitude(), 0.33f) / 0.33f;

            vecShotVector += fAccuracy * CVector(CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                 CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                 CGeneral::GetRandomNumberInRange(-0.1f, 0.1f));
        }

        if (pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle &&
            !pThisPed->m_pMyVehicle->m_nVehicleFlags.bVehicleCanBeTargetted)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                 !((CVehicle *)pThisPed->m_pAttachToEntity)->m_nVehicleFlags.bVehicleCanBeTargetted)
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;

        if (pThisPed->IsPlayer())
            CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }
    else if (pThisPed && pThisPed->IsPlayer() &&
             (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_ATTACHED ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING))
    {
        CVector vecStartPos;
        if (pTargetPosn == NULL)
            TheCamera.Find3rdPersonCamTargetVector(pWeaponInfo->GetWeaponRange() * 3.0f, vecShotOrigin, vecStartPos,
                                                   vecShotVector);
        else
            vecShotVector = *pTargetPosn;

        fxShotVector = vecShotVector - vecShotOrigin;
        fxShotVector.Normalise();

        if (fAccuracy != 0.0f)
        {
            fAccuracy *= MIN(1.0f, 3.0f * fPlayerAimScaleDist / pWeaponInfo->GetWeaponRange());
            fAccuracy *= fPlayerAimScale * pThisPed->GetPlayerData()->m_fAttackButtonCounter;

            CVector vecRight, vecUp;
            if (TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON ||
                TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
            {
                vecUp = TheCamera.Cams[0].Up;
                vecRight = CrossProduct(TheCamera.Cams[0].Front, vecUp);
                vecRight.Normalise();
            }
            else if (TheCamera.Cams[0].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
            {
                CVector vecTempFront;
                TheCamera.Cams[0].Get_TwoPlayer_AimVector(vecTempFront);
                vecUp = TheCamera.Cams[0].Up;
                vecRight = CrossProduct(TheCamera.Cams[0].Front, vecUp);
                vecRight.Normalise();
            }
            else
            {
                vecRight = CrossProduct(vecShotVector, CVector(0.0f, 0.0f, 1.0f));
                vecRight.Normalise();
                vecUp = CrossProduct(vecRight, vecShotVector);
                vecUp.Normalise();
            }

            vecShotVector += fAccuracy * vecRight * CMaths::Sin(CTimer::GetTimeInMilliseconds() * fPlayerAimRotRate);
            vecShotVector += fAccuracy * vecUp * CMaths::Cos(CTimer::GetTimeInMilliseconds() * fPlayerAimRotRate);

            pThisPed->GetPlayerData()->m_fAttackButtonCounter += pWeaponInfo->GetWeaponDamage() / 25.0f;
        }

        if (pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle &&
            !pThisPed->m_pMyVehicle->m_nVehicleFlags.bVehicleCanBeTargetted)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                 !((CVehicle *)pThisPed->m_pAttachToEntity)->m_nVehicleFlags.bVehicleCanBeTargetted)
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;
        else
            CWorld::pIgnoreEntity = pEntity;

        CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeCarTyres = true;
        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecStartPos, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);

        if (pHitEntity)
        {
            if ((colPoint.GetPosition() - vecStartPos).Magnitude2D() >
                TargetWeaponRangeMultiplier(pHitEntity, pThisPed) * pWeaponInfo->GetWeaponRange())
                pHitEntity = NULL;
        }

        if (pHitEntity)
            CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, m_eWeaponType, vecStartPos, vecShotVector);
    }
    else if (pEntity->GetIsTypeVehicle())
    {
        float fHunterGunAccuracy = 0.6f;
        vecShotVector = pEntity->GetMatrix().GetForward();

        fxShotVector = vecShotVector;

        if (pEntity->GetStatus() == STATUS_PLAYER || pEntity->GetStatus() == STATUS_PLAYER_REMOTE)
        {
            vecShotVector *= pWeaponInfo->GetWeaponRange();
            vecShotVector += vecShotOrigin;

            bool bDoVehicles = ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_HELI ||
                               ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_PLANE;

            DoDriveByAutoAiming(pEntity->GetStatus() == STATUS_PLAYER_REMOTE ? FindPlayerPed(-1)
                                                                             : ((CVehicle *)pEntity)->pDriver,
                                (CVehicle *)pEntity, &vecShotOrigin, &vecShotVector, bDoVehicles);

            vecShotVector -= vecShotOrigin;
            vecShotVector.Normalise();
            if (pEntity->GetModelIndex() == MODEL_SEASPAR || pEntity->GetModelIndex() == MODEL_SPARROW ||
                pEntity->GetModelIndex() == MODEL_RCTIGER)
                fHunterGunAccuracy = 0.1f;
            else
                fHunterGunAccuracy = 0.3f;
        }

        vecShotVector += fHunterGunAccuracy * CVector(CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                      CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                      CGeneral::GetRandomNumberInRange(-0.1f, 0.1f));
        vecShotVector.Normalise();
        vecShotVector *= pWeaponInfo->GetWeaponRange();
        vecShotVector += vecShotOrigin;

        CWorld::pIgnoreEntity = pEntity;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }
    else
    {
        vecShotVector = pEntity->GetMatrix().GetForward() * pWeaponInfo->GetWeaponRange() + vecShotGunBarrel;
        fxShotVector = pEntity->GetMatrix().GetForward();

        if (pThisPed && pThisPed->m_nPedFlags.bDoomAim &&
            !(pThisPed->IsPlayer() && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM)))
            DoDoomAiming(pEntity, &vecShotOrigin, &vecShotVector);

        if (pThisPed && pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed && pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle())
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;
        else
            CWorld::pIgnoreEntity = pEntity;

        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }

    CEventGunShot eventGunShot(pEntity, vecShotOrigin, vecShotVector,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);

    CEventGunShotWhizzedBy eventGunShotWhizzedBy(pEntity, vecShotOrigin, vecShotVector,
                                                 m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED);
    GetEventGlobalGroup()->Add(eventGunShotWhizzedBy, false);

    g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pEntity);

    vecShotOrigin = *pStartPosn;

    if (bCreateGunFx)
    {
        float fGunShellSize = 0.0f;
        float fGunShellPosAdd = 0.0f;

        switch (m_eWeaponType)
        {
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_MINIGUN:
        {
            static uint8 counter = 0;
            if (pWeaponInfo->GetWeaponFiringRate() < 50)
            {
                if (++counter & 1)
                    break;
            }
            fGunShellSize = 0.25f;
            fGunShellPosAdd = 0.65f;
            break;
        }
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_TEC9:
            fGunShellSize = 0.3f;
            fGunShellPosAdd = 0.2f;
            break;
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SNIPERRIFLE:
            fGunShellSize = 0.25f;
            fGunShellPosAdd = 0.2f;
            break;
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
            fGunShellSize = 0.45f;
            fGunShellPosAdd = 0.3f;
            break;
        default:
            break;
        }

        if (fGunShellSize > 0.0f)
        {
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecShotGunBarrel, CVector(0.0f, 0.0f, 0.0f), 3.0f,
                                   0.25f, 0.22f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);

            bool bDoGunFlash = true;
            if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->m_pWeaponFlashFrame)
                bDoGunFlash = false;

            g_fx.TriggerGunshot(pEntity, vecShotGunBarrel, fxShotVector, bDoGunFlash);

            CVector gunshellPos = vecShotGunBarrel;
            gunshellPos.x -= fxShotVector.x * fGunShellPosAdd;
            gunshellPos.y -= fxShotVector.y * fGunShellPosAdd;
            gunshellPos.z -= fxShotVector.z * fGunShellPosAdd;
            AddGunshell(pEntity, gunshellPos, CVector2D::ConvertTo2D(pEntity->GetMatrix().GetRight()), fGunShellSize);
        }
    }

    if (pTargetEnt ? (pTargetEnt->GetIsPhysical() && ((CPhysical *)pTargetEnt)->m_nPhysicalFlags.bIsInWater)
                   : ((pThisPed && pThisPed->IsPlayer() && vecShotVector.z < vecShotOrigin.z) ||
                      ((pEntity->GetStatus() == STATUS_PLAYER || pEntity->GetStatus() == STATUS_PLAYER_REMOTE) &&
                       vecShotVector.z < vecShotOrigin.z)))
    {
        CVector waterPos;
        if ((pHitEntity && CWaterLevel::TestLineAgainstWater(vecShotOrigin, colPoint.GetPosition(), &waterPos)) ||
            (!pHitEntity && CWaterLevel::TestLineAgainstWater(vecShotOrigin, vecShotVector, &waterPos)))
        {
            g_fx.TriggerBulletSplash(waterPos);

            AudioEngine.ReportBulletHit(NULL, SURFACE_TYPE_WATER_SHALLOW, waterPos, 0.0f);
        }
    }

    int nLookSpreadShots = 0;
    if (CWorld::fWeaponSpreadRate > 0.0f && pHitEntity &&
        !(pHitEntity->GetIsTypeVehicle() && colPoint.GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
          colPoint.GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
    {
        while (pHitEntity)
        {
            nLookSpreadShots++;
            int p;
            int nNumPellets = m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN ? SPAS_NUM_PELLETS : SHOTGUN_NUM_PELLETS;

            CMatrix hitPointMatrix;
            SetUpPelletCol(nNumPellets, pEntity, pHitEntity, vecShotOrigin, colPoint, hitPointMatrix);

            float aPelletLineRatios[MAX_SHOTGUN_PELLETS];
            for (p = 0; p < MAX_SHOTGUN_PELLETS; p++)
                aPelletLineRatios[p] = 1.0f;

            CColModel *pHitCol;
            if (pHitEntity->GetIsTypePed())
                pHitCol = ((CPedModelInfo *)CModelInfo::GetModelInfo(pHitEntity->GetModelIndex()))
                              ->AnimatePedColModelSkinned((RpClump *)pHitEntity->m_pRwObject);
            else
                pHitCol = &pHitEntity->GetColModel();

            CCollision::ProcessColModels(hitPointMatrix, ms_PelletTestCol, pHitEntity->GetMatrix(), *pHitCol,
                                         CWorld::m_aTempColPts, CWorld::m_aTempColPts, aPelletLineRatios, false);

            int nCountHits = 0;
            int nLastHit = 0;
            for (p = 0; p < nNumPellets; p++)
            {
                if (aPelletLineRatios[p] < 1.0f)
                {
                    nCountHits++;
                    nLastHit = p;
                }
            }

            for (p = 0; p < nNumPellets; p++)
            {
                if (aPelletLineRatios[p] < 1.0f)
                {
                    if (p == nLastHit)
                        DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &CWorld::m_aTempColPts[p].GetPosition(),
                                       &CWorld::m_aTempColPts[p], -nCountHits);
                    else
                        DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &CWorld::m_aTempColPts[p].GetPosition(),
                                       &CWorld::m_aTempColPts[p], 1);
                }
            }

            if (pHitEntity->GetIsTypePed() || pHitEntity->GetIsTypeVehicle())
            {
                if ((aPelletLineRatios[0] == 1.0f || (float)nCountHits / (float)nNumPellets < 0.5f) &&
                    nLookSpreadShots < 2)
                {
                    CWorld::pIgnoreEntity = pHitEntity;
                    pHitEntity = NULL;
                    vecShotOrigin = colPoint.GetPosition();
                    ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true,
                                       true, true, true, true, false, false);
                }
                else
                    pHitEntity = NULL;
            }
            else
            {
                DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &vecShotVector, &colPoint, 0);
                pHitEntity = NULL;
            }
        }
    }
    else
        DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &vecShotVector, &colPoint, 0);

    CWorld::ResetLineTestOptions();

    return true;
}

void CWeapon::AddGunshell(CEntity *pEntity, const CVector &posGunshell, const CVector2D &dirGunshell,
                          float fGunshellSize)
{
    if (pEntity == NULL)
        return;

    if (!pEntity->GetIsOnScreen())
        return;

    CVector vec = TheCamera.GetPosition() - pEntity->GetPosition();
    if (vec.MagnitudeSqr() > 100.0f)
        return;

    CVector gunshellSpeed;
    gunshellSpeed.x = dirGunshell.x * 20.0f * 0.05f;
    gunshellSpeed.y = dirGunshell.y * 20.0f * 0.05f;
    gunshellSpeed.z = CGeneral::GetRandomNumberInRange(0.02f, 0.08f) * 20.0f;

    const int32 rot_spd = CGeneral::GetRandomNumberInRange(-20, 20);

    FxPrtMult_c fxMults(0.5f, 0.5f, 0.5f, 1.0f, fGunshellSize, 1.0f, 1.0f);
    if (m_eWeaponType == WEAPONTYPE_SHOTGUN || m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN)
    {
        fxMults.m_red = 0.6f;
        fxMults.m_green = 0.1f;
        fxMults.m_blue = 0.1f;
    }

    g_fx.m_fxSysGunshell->AddParticle((RwV3d *)&posGunshell, (RwV3d *)&gunshellSpeed, 0.0f, &fxMults, -1.0f, 1.2f, 0.6f,
                                      0);
}

bool8 CWeapon::GenerateDamageEvent(CPed *pHitPed, CEntity *pEntity, eWeaponType WeaponType, Int32 WeaponDamage,
                                   ePedPieceTypes PieceType, Int32 dir)
{
    bool8 bReturnVal;

    CPedDamageResponseCalculator damageResponseCalculator(pEntity, (float)WeaponDamage, WeaponType, PieceType, false);
    CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WeaponType, PieceType, dir, false,
                       pHitPed->m_nPedFlags.bInVehicle);

    if (pHitPed->m_nHealth <= 0.0f && CLocalisation::Blood() && CLocalisation::KickingWhenDown() &&
        pHitPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
        pHitPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_DEAD)
    {
        CAnimBlendAssociation *pNewAnim;
        // GetRwObject() here, where the rest of the function reads m_pRwObject: the DWARF lists no GetRwObject at
        // these two lines, but its load is merged with the else branch's (line 0) and arm64 only matches with it
        if (RpAnimBlendClumpGetFirstAssociation((RpClump *)pHitPed->GetRwObject(), ABA_FLAG_USER4))
            pNewAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->GetRwObject(), ANIM_STD_PED,
                                                    ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
        else
            pNewAnim =
                CAnimManager::BlendAnimation((RpClump *)pHitPed->GetRwObject(), ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 8.0f);
        if (pNewAnim)
        {
            pNewAnim->SetCurrentTime(0.0f);
            pNewAnim->SetFlag(ABA_FLAG_ISPLAYING);
            pNewAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        }
        return true;
    }

    if (!pHitPed->IsAlive())
        return true;

    if (!event.AffectsPed(pHitPed))
    {
#ifdef SAMP_BUILD
        // Remote SA-MP player peds have bNotDamagedByMelee/Bullets=1 so local GTA physics
        // cannot kill them locally, but we still report local player melee/collision hits to SA-MP.
        if (pEntity &&
            (pEntity == FindPlayerPed(-1) ||
             (pEntity->GetType() == ENTITY_TYPE_VEHICLE && ((CVehicle *)pEntity)->pDriver == FindPlayerPed(-1))) &&
            pHitPed != FindPlayerPed(-1))
        {
            SampHook_OnPedDamage(pHitPed, pEntity, (int)WeaponType, (int)PieceType, (float)WeaponDamage);
        }
#endif
        return false;
    }

    if (FindPlayerPed(-1) == pEntity)
        CCrime::ReportCrime(CRIME_HIT_PED, pHitPed, (CPed *)pEntity);

    damageResponseCalculator.ComputeDamageResponse(pHitPed, event.GetDamageResponseData(), true);

    bReturnVal = true;
    if (CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_MELEE ||
        (pEntity && WeaponType == WEAPONTYPE_FALL && pEntity->GetIsTypeObject()))
    {
        if (!pHitPed->m_nPedFlags.bInVehicle)
        {
            if (pHitPed->m_nHealth <= 0.0f)
                event.ComputeDeathAnim(pHitPed, true);
            else
                event.ComputeDamageAnim(pHitPed, true);

            CAnimBlendAssociation *pAnim;
            if (event.GetAnimId() >= ANIM_STD_HITBYGUN_FRONT && event.GetAnimId() <= ANIM_STD_HITBYGUN_RIGHT)
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pHitPed->m_pRwObject, event.GetAnimId());
                if (pAnim == NULL)
                    pAnim = CAnimManager::AddAnimation((RpClump *)pHitPed->m_pRwObject, event.GetAnimGroup(),
                                                       event.GetAnimId());
                pAnim->SetBlendAmount(0.0f);
                pAnim->SetBlendDelta(event.GetAnimBlend());
                pAnim->SetSpeed(event.GetAnimSpeed());
                pAnim->SetCurrentTime(0.0f);
                event.SetAnimAdded();
            }
            // ANIM_STD_NUM: no animation; ANIM_DOOR_OPENLEFT: ComputeDamageAnim's marker for an active task that
            // refused to abort (the damage isn't taken)
            else if (event.GetAnimId() != ANIM_STD_NUM && event.GetAnimId() != ANIM_DOOR_OPENLEFT)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, event.GetAnimGroup(),
                                                     event.GetAnimId(), event.GetAnimBlend());
                pAnim->SetSpeed(event.GetAnimSpeed());
                event.SetAnimAdded();
            }
            else
            {
                bReturnVal = event.GetAnimId() != ANIM_DOOR_OPENLEFT;
            }
        }
    }

    {
        bool bIsStealthKill = false;
        if (pEntity && pEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pInflictorPed = (CPed *)pEntity;
            CTask *pTaskActive = pInflictorPed->GetPedIntelligence()->GetTaskActive();
            if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
                bIsStealthKill = true;
            else if (WeaponType == WEAPONTYPE_PISTOL_SILENCED)
                bIsStealthKill = true;
        }
        event.SetIsStealthMode(bIsStealthKill);
    }

    if (!pHitPed->m_nPedFlags.bInVehicle || pHitPed->m_nHealth <= 0.0f ||
        !(pHitPed->GetPedIntelligence()->GetTaskActive() &&
          pHitPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
        pHitPed->GetPedIntelligence()->AddEvent(event, false);

    return bReturnVal;
}

void CWeapon::DoBulletImpact(CEntity *pEntity, CEntity *pHitEntity, CVector *pShotOrigin, CVector *pShotTarget,
                             CColPoint *pColPoint, int nIncrementalHit)
{
    CVector Temp;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    if (pEntity && pEntity->GetIsTypePed())
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, ((CPed *)pEntity)->GetWeaponSkill());

    CPlayerPed *pPlayerPed = NULL;
    if (pEntity && pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer() == true)
    {
        pPlayerPed = (CPlayerPed *)pEntity;
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pHitEntity, pPlayerPed);
    }
#ifdef SAMP_BUILD
    if ((pPlayerPed || (pEntity && pEntity->GetStatus() == STATUS_PLAYER)) &&
        nIncrementalHit <= 0 && pHitEntity != pEntity)
    {
        const CVector sampHitPos = pHitEntity ? pColPoint->GetPosition() : *pShotTarget;
        SampHook_OnBulletImpact(pHitEntity, (int)m_eWeaponType,
                                pShotOrigin->x, pShotOrigin->y, pShotOrigin->z,
                                sampHitPos.x, sampHitPos.y, sampHitPos.z);
    }
#endif

    if (pHitEntity)
    {
        if (nIncrementalHit)
        {
            Temp = pColPoint->GetPosition() - *pShotOrigin;
            Temp = 0.4f * Temp + *pShotOrigin;
        }
        else
            Temp = *pShotOrigin;

        CBulletTraces::AddTrace(&Temp, &pColPoint->GetPosition(), m_eWeaponType, pEntity);

        if ((pPlayerPed && pHitEntity != pEntity) || pEntity->GetStatus() == STATUS_PLAYER)
        {
            if (pHitEntity->GetIsTypePed() || pHitEntity->GetIsTypeVehicle() || pHitEntity->GetIsTypeObject())
            {
                if (CStats::GetStatValue(BULLETS_HIT) <= CStats::GetStatValue(ROUNDS_FIRED))
                {
                    CStats::IncrementStat(BULLETS_HIT, 1.0f);
                }
            }

            if (m_eWeaponType >= WEAPONTYPE_PISTOL && m_eWeaponType <= WEAPONTYPE_TEC9)
            {
                bool8 bValidShot = false;
                if (pEntity->GetIsTypePed())
                {
                    CPed *pPed = (CPed *)pEntity;
                    // the PC 1.0 build reads the lock-on target first, the hit entity as its fallback (#2419); Android's
                    // DWARF has the inlined GetWeaponLockOnTarget and the test on the line after this declaration
                    CEntity *pTestEntityHealth = pHitEntity;
                    if (pPed->GetWeaponLockOnTarget())
                        pTestEntityHealth = pPed->GetWeaponLockOnTarget();

                    if (pTestEntityHealth->GetIsTypePed() && ((CPed *)pTestEntityHealth)->m_nHealth > 0.0f)
                        bValidShot = true;
                    else if (pTestEntityHealth->GetIsTypeVehicle() &&
                             ((CVehicle *)pTestEntityHealth)->m_nHealth > 0.0f &&
                             pTestEntityHealth->GetStatus() != STATUS_WRECKED)
                        bValidShot = true;
                    else if (pTestEntityHealth->GetIsTypeObject() && ((CObject *)pTestEntityHealth)->m_fHealth > 0.0f &&
                             ((CObject *)pTestEntityHealth)->m_nCollisionDamageEffect &&
                             ((CObject *)pTestEntityHealth)->m_pObjectInfo->m_fCollisionDamageMultiplier >= 0.5f)
                        bValidShot = true;

                    if (pTestEntityHealth->GetIsTypeVehicle() &&
                        (!((CVehicle *)pTestEntityHealth)->m_nVehicleFlags.bCanBeDamaged ||
                         ((CPhysical *)pTestEntityHealth)->m_nPhysicalFlags.bNotDamagedByBullets))
                        bValidShot = false;

                    if (pTestEntityHealth->GetIsTypeVehicle() &&
                        pColPoint->GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                        pColPoint->GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL &&
                        ((CVehicle *)pTestEntityHealth)->BurstTyre(pColPoint->GetPieceTypeB(), true) == false)
                        bValidShot = false;

                    if (pTestEntityHealth->GetIsTypePed() &&
                        CPedGroups::AreInSameGroup((CPed *)pTestEntityHealth, pPed))
                        bValidShot = false;
                }

                if (bValidShot)
                    CStats::UpdateStatsWhenWeaponHit(m_eWeaponType);
            }
        }

        if (pHitEntity->GetIsTypePed())
        {
            CPed *pHitPed = (CPed *)pHitEntity;
            CPed *pThisPed = NULL;
            if (pEntity->GetIsTypePed())
                pThisPed = (CPed *)pEntity;

            if (pThisPed && pThisPed->GetPedType() == pHitPed->GetPedType() &&
                pThisPed->GetPedType() != PEDTYPE_CIVMALE && pThisPed->GetPedType() != PEDTYPE_CIVFEMALE &&
                !pThisPed->IsPlayer())
                return;

            if (pHitPed == pThisPed)
                return;

            bool8 damageEventAccepted = true;
            if (nIncrementalHit <= 0)
            {
                CVector vBulletPath = *pShotTarget - *pShotOrigin;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, pColPoint->GetNormal());
                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = CMaths::ASin(-fDotP) * 180.0f / PI;
                    AudioEngine.ReportBulletHit(pHitEntity, pColPoint->GetSurfaceTypeB(), pColPoint->GetPosition(),
                                                fAngleOfIncidence);
                }

                CVector vecTarget = pHitEntity->GetPosition();
                CVector2D vec2DPedDist(pShotOrigin->x - vecTarget.x, pShotOrigin->y - vecTarget.y);
                int32 dir = pHitPed->GetLocalDirection(vec2DPedDist);

                Int32 DamageDone = pWeaponInfo->m_nDamage;
                if (nIncrementalHit < 0)
                    DamageDone *= -nIncrementalHit;

                if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer() == true &&
                    (pHitEntity->GetPosition() - *pShotOrigin).Magnitude() < 1.0f &&
                    !pHitPed->m_nPedFlags.bNoCriticalHits && m_eWeaponType != WEAPONTYPE_SHOTGUN &&
                    m_eWeaponType != WEAPONTYPE_SPAS12_SHOTGUN)
                    DamageDone = 150;

                damageEventAccepted = GenerateDamageEvent(pHitPed, pEntity, m_eWeaponType, DamageDone,
                                                          (ePedPieceTypes)pColPoint->GetPieceTypeB(), dir);
            }

            if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer() == true)
            {
                CCrime::ReportCrime(CRIME_SHOOT_PED, pHitEntity, (CPed *)pEntity);
            }

            if (CLocalisation::Blood() && damageEventAccepted)
            {
                uint8 magBlood = 8;
                if (nIncrementalHit)
                    magBlood = 4;

                if (pColPoint->GetPieceTypeB() == PED_SPHERE_HEAD)
                {
                    magBlood = 16;
                    if (pHitPed->m_nHealth < 0.0f)
                        magBlood = 32;
                }

                g_fx.AddBlood(pColPoint->GetPosition(), pColPoint->GetNormal(), magBlood,
                              pHitPed->m_lightingFromCollision);
            }
        }
        else
        {
            CGlass::WasGlassHitByBullet(pHitEntity, pColPoint->GetPosition());
            uint8 nNumParticles = 8;
            if (nIncrementalHit)
                nNumParticles = 2;

            switch (pHitEntity->GetType())
            {
            case ENTITY_TYPE_VEHICLE:
                if (pColPoint->GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                    pColPoint->GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                {
                    bool tyreBurst = ((CVehicle *)pHitEntity)->BurstTyre(pColPoint->GetPieceTypeB(), true);
                    g_fx.AddTyreBurst(pColPoint->GetPosition(), pColPoint->GetNormal());
#ifdef SAMP_BUILD
                    if (tyreBurst && (pPlayerPed || (pEntity && pEntity->GetStatus() == STATUS_PLAYER)))
                    {
                        SampHook_OnVehicleTireBurst(pHitEntity);
                    }
#endif

                    if (pEntity && pEntity->GetType() == ENTITY_TYPE_PED)
                    {
                        CVehicle *pVeh = (CVehicle *)pHitEntity;
                        if (pVeh->pDriver)
                        {
                            CEventVehicleDamageWeapon event(pVeh, pEntity, m_eWeaponType);
                            pVeh->pDriver->GetPedIntelligence()->AddEvent(event, false);
                        }
                        for (int loop = 0; loop < pVeh->m_nMaxPassengers; loop++)
                        {
                            if (pVeh->pPassengers[loop])
                            {
                                CEventVehicleDamageWeapon event(pVeh, pEntity, m_eWeaponType);
                                pVeh->pPassengers[loop]->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                    }
                }
                else
                {
                    float fDamage = pWeaponInfo->GetWeaponDamage();
                    if (pPlayerPed &&
                        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
                        fDamage *= 2.0f;

                    ((CVehicle *)pHitEntity)->InflictDamage(pEntity, m_eWeaponType, fDamage, pColPoint->GetPosition());

                    if (TheCamera.IsSphereVisible(pColPoint->GetPosition(), 1.0f) == true)
                    {
                        float lightMult = CColTriangle::CalculateLighting(pColPoint->GetLightingB(), 0.5f);
                        g_fx.AddBulletImpact(pColPoint->GetPosition(), pColPoint->GetNormal(),
                                             pColPoint->GetSurfaceTypeB(), nNumParticles, lightMult);
                    }

                    float fShootForce = -10.0f;
                    switch (m_eWeaponType)
                    {
                    case WEAPONTYPE_DESERT_EAGLE:
                    case WEAPONTYPE_MINIGUN:
                        fShootForce = -20.0f;
                        break;
                    case WEAPONTYPE_SHOTGUN:
                    case WEAPONTYPE_SPAS12_SHOTGUN:
                        fShootForce = -4.0f;
                        break;
                    default:
                        break;
                    }

                    if (g_LoadMonitor.GetProcLevel() < eProcLevelHigh)
                    {
                        fShootForce *= CMaths::Min(1.0f, ((CPhysical *)pHitEntity)->m_fMass / 1000.0f);
                        ((CPhysical *)pHitEntity)
                            ->ApplyForce(fShootForce * pColPoint->GetNormal(),
                                         pColPoint->GetPosition() - pHitEntity->GetPosition(), true);
                    }
                }
                break;
            case ENTITY_TYPE_BUILDING:
                if (TheCamera.IsSphereVisible(pColPoint->GetPosition(), 1.0f) == true)
                {
                    float lightMult = CColTriangle::CalculateLighting(pColPoint->GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(pColPoint->GetPosition(), pColPoint->GetNormal(), pColPoint->GetSurfaceTypeB(),
                                         nNumParticles, lightMult);
                }
                if (pPlayerPed)
                {
                    if (pPlayerPed->GetPlayerData())
                        pPlayerPed->GetPlayerData()->m_nModelIndexOfLastBuildingShot = pHitEntity->GetModelIndex();
                }
                break;
            case ENTITY_TYPE_OBJECT:
            {
                if (TheCamera.IsSphereVisible(pColPoint->GetPosition(), 1.0f) == true)
                {
                    float lightMult = CColTriangle::CalculateLighting(pColPoint->GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(pColPoint->GetPosition(), pColPoint->GetNormal(), pColPoint->GetSurfaceTypeB(),
                                         nNumParticles, lightMult);
                }

                CObject *pObj = (CObject *)pHitEntity;
                if (pObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
                {
                    // the object's gun break mode: 1 breaks it outright, 2 scales the damage by its smash multiplier
                    if (pObj->m_pObjectInfo->m_gunBreakMode == 1)
                        pObj->ObjectDamage(151.0f, &pColPoint->GetPosition(), &pColPoint->GetNormal(), pEntity,
                                           m_eWeaponType);
                    else if (pObj->m_pObjectInfo->m_gunBreakMode == 2)
                        pObj->ObjectDamage(151.0f * pObj->m_pObjectInfo->m_smashMult, &pColPoint->GetPosition(),
                                           &pColPoint->GetNormal(), pEntity, m_eWeaponType);
                    else
                        pObj->ObjectDamage(50.0f, &pColPoint->GetPosition(), &pColPoint->GetNormal(), pEntity,
                                           m_eWeaponType);
                }
                else if (!pObj->m_nPhysicalFlags.bInfiniteMass &&
                         pObj->m_pObjectInfo->m_fCollisionDamageMultiplier < 99.9f)
                {
                    if (pObj->GetIsStatic() && pObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
                    {
                        pObj->SetIsStatic(false);
                        pObj->AddToMovingList();
                    }
                    if (!pObj->GetIsStatic())
                    {
                        float fShootForce = -2.0f;
                        if (pObj->m_nPhysicalFlags.bPoolBallPhysics || pObj->m_nPhysicalFlags.bDoorPhysics)
                            fShootForce = -0.2f;
                        if (nIncrementalHit)
                            fShootForce *= 0.2f;
                        pObj->ApplyForce(fShootForce * pColPoint->GetNormal(),
                                         pColPoint->GetPosition() - pObj->GetPosition(), true);
                    }
                    pObj->ObjectDamage(50.0f, &pColPoint->GetPosition(), &pColPoint->GetNormal(), pEntity,
                                       m_eWeaponType);
                }
                else
                    pObj->ObjectDamage(50.0f, &pColPoint->GetPosition(), &pColPoint->GetNormal(), pEntity,
                                       m_eWeaponType);
                break;
            }
            default:
                break;
            }

            if (nIncrementalHit <= 0)
            {
                CVector vBulletPath = *pShotTarget - *pShotOrigin;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, pColPoint->GetNormal());
                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = CMaths::ASin(-fDotP) * 180.0f / PI;
                    AudioEngine.ReportBulletHit(pHitEntity, pColPoint->GetSurfaceTypeB(), pColPoint->GetPosition(),
                                                fAngleOfIncidence);
                }
            }
        }
    }
    else
    {
        CVector VecTarget;
        CBulletTraces::AddTrace(pShotOrigin, pShotTarget, m_eWeaponType, pEntity);
    }

    if (pEntity && pEntity->GetIsTypePed())
    {
        CPed *pPed = (CPed *)pEntity;
        if (pPed->GetPedType() == PEDTYPE_PLAYER1 || pPed->GetPedType() == PEDTYPE_PLAYER2)
        {
            CPad::GetPad(pPed->GetPedType())
                ->StartShake_Distance(FIRED_PAD_SHAKE_DURATION, FIRED_PAD_SHAKE_FREQUENCY,
                                      FindPlayerPed(-1)->GetPosition().x, FindPlayerPed(-1)->GetPosition().y,
                                      FindPlayerPed(-1)->GetPosition().z);
        }
    }
}

// Both vecDirn sites are an if/else with the subtraction in each branch: the original's line table has the
// pTargetEnt test, GetPosition() on the next line and the one inlined operator- two lines further (SimplifyCFG sank
// the two subtractions into one), and that operator-'s v1/v2 have no locations, as ours now (a ?: kept them in r0).
// The second site's statements are at one tab more than the function body (Normalise's column), so it's an
// else if, not an if inside the else. The rocket type's if/else is braced: the original's select is at the then
// block's closing brace (1998:3), five lines after vecStart's copy.
bool CWeapon::FireProjectile(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn,
                             float fThrowForce)
{
    CVector vecStart;
    CVector vecEnd;
    eWeaponType FireWeaponType;

    FireWeaponType = m_eWeaponType;

    if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER || m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS)
    {
        vecStart = *pPosn;

        if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS)
        {
            FireWeaponType = WEAPONTYPE_ROCKET_HS;
        }
        else
        {
            FireWeaponType = WEAPONTYPE_ROCKET;
        }

        if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer())
        {
            if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS))
                return false;

            *pPosn += TheCamera.Cams[TheCamera.ActiveCam].Front;
        }
        else
            *pPosn += pEntity->GetMatrix().GetForward();

        if (pEntity->GetIsTypePed())
        {
            if (((CPed *)pEntity)->IsPlayer())
            {
                CPlayerPedData *pPlayerPedData = ((CPed *)pEntity)->GetPlayerData();

                if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS && CWeaponEffects::IsLockedOn(0) &&
                    pPlayerPedData->m_FireHSMissilePressedTime)
                {
                    CEntity *pTargetEntity =
                        PickTargetForHeatSeekingMissile(pEntity->GetPosition(), pEntity->GetMatrix().GetForward(), 1.2f,
                                                        pEntity, false, pPlayerPedData->m_LastHSMissileTarget);

                    uint32 delta_ms = CTimer::GetTimeInMilliseconds() - pPlayerPedData->m_FireHSMissilePressedTime;
                    if (pTargetEntity && pTargetEntity == pPlayerPedData->m_LastHSMissileTarget &&
                        delta_ms > HS_MISSILE_LOCK_ON_TIME_MS)
                    {
                        gCrossHair[0].m_red = 255;
                        gCrossHair[0].m_green = 0;
                        gCrossHair[0].m_blue = 0;
                        gCrossHair[0].m_bLockedOn = true;
                        gCrossHair[0].clearTargetTimer = 0;

                        pTargetEnt = pTargetEntity;
                    }
                    else
                    {
                        FireWeaponType = WEAPONTYPE_ROCKET;
                        pTargetEnt = NULL;
                    }
                }
                else
                {
                    FireWeaponType = WEAPONTYPE_ROCKET;
                    pTargetEnt = NULL;
                }
            }
            else if (pTargetEnt || pTargetPosn)
            {
                CVector vecDirn;
                if (pTargetEnt)
                    vecDirn = pTargetEnt->GetPosition() - vecStart;
                else
                    vecDirn = *pTargetPosn - vecStart;

                vecDirn.Normalise();
                vecDirn *= 8.0f;
                vecDirn += vecStart;

                CWorld::pIgnoreEntity = pEntity;
                if (!CWorld::GetIsLineOfSightClear(vecStart, vecDirn, true, false, false, false, false, false, false))
                {
                    CWorld::pIgnoreEntity = NULL;
                    return false;
                }
                CWorld::pIgnoreEntity = NULL;
            }
        }

        vecEnd = *pPosn;
    }
    else
    {
        float fIniForwardPos = DotProduct(*pPosn - pEntity->GetPosition(), pEntity->GetMatrix().GetForward());
        if (fIniForwardPos < 0.3f)
            *pPosn += (0.3f - fIniForwardPos) * pEntity->GetMatrix().GetForward();

        vecEnd = *pPosn;

        if (pPosn->z - pEntity->GetPosition().z > 0.0f)
            vecEnd += 0.6f * pEntity->GetMatrix().GetForward();

        vecStart = *pPosn - pEntity->GetPosition();
        float fDotForward = DotProduct(vecStart, pEntity->GetMatrix().GetForward());
        vecStart = *pPosn - fDotForward * pEntity->GetMatrix().GetForward();
    }

    CWorld::pIgnoreEntity = pEntity;

    if (!CWorld::GetIsLineOfSightClear(vecStart, vecEnd, true, true, false, true, false, false, false))
    {
        if (FireWeaponType != WEAPONTYPE_GRENADE && FireWeaponType != WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            CProjectileInfo::RemoveNotAdd(pEntity, FireWeaponType, *pPosn);
        else if (pEntity->GetIsTypePed())
        {
            vecStart = pEntity->GetPosition() - pEntity->GetMatrix().GetForward();
            vecStart.z -= 0.4f;
            if (!CWorld::TestSphereAgainstWorld(vecStart, 0.3f, NULL, false, false, true, false, false, false))
                CProjectileInfo::AddProjectile(pEntity, FireWeaponType, vecStart, 0.0f, NULL, pTargetEnt);
            else
                CProjectileInfo::RemoveNotAdd(pEntity, FireWeaponType, *pPosn);
        }
    }
    else if (FireWeaponType == WEAPONTYPE_ROCKET && (pTargetEnt || pTargetPosn))
    {
        CVector vecDirn;
        if (pTargetEnt)
            vecDirn = pTargetEnt->GetPosition() - vecStart;
        else
            vecDirn = *pTargetPosn - vecStart;

        vecDirn.Normalise();
        CProjectileInfo::AddProjectile(pEntity, WEAPONTYPE_ROCKET, *pPosn, fThrowForce, &vecDirn, pTargetEnt);
    }
    else
    {
        CProjectileInfo::AddProjectile(pEntity, FireWeaponType, *pPosn, fThrowForce, NULL, pTargetEnt);
    }

    CWorld::pIgnoreEntity = NULL;

    if (pEntity->GetIsTypePed())
    {
        CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, pEntity, (CPed *)pEntity);
        g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pEntity);
    }
    else if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->pDriver)
    {
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pEntity, ((CVehicle *)pEntity)->pDriver);
        g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, ((CVehicle *)pEntity)->pDriver);
    }

    CVector vecShotVector;
    if (pTargetEnt)
        vecShotVector = pTargetEnt->GetPosition();
    else if (pTargetPosn)
        vecShotVector = *pTargetPosn;
    else
        vecShotVector = *pPosn;

    CEventGunShot eventGunShot(pEntity, *pPosn, vecShotVector,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);

    return true;
}

bool CWeapon::FireAreaEffect(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CVector vecShotVector, vecShotDestination;

    CVector vecShotOrigin = *pPosn;

    float fShotHeading;
    if (pTargetEnt)
        fShotHeading = CGeneral::GetAngleBetweenPoints(pTargetEnt->GetPosition().x, pTargetEnt->GetPosition().y,
                                                       vecShotOrigin.x, vecShotOrigin.y);
    else if (pTargetPosn)
        fShotHeading =
            CGeneral::GetAngleBetweenPoints(pTargetPosn->x, pTargetPosn->y, vecShotOrigin.x, vecShotOrigin.y);
    else
        fShotHeading = pEntity->GetHeading() * 180.0f / PI;

    if (pTargetEnt || pTargetPosn)
    {
        vecShotDestination = CVector(0.0f, 0.0f, 0.0f);

        if (pTargetPosn)
            vecShotDestination = *pTargetPosn;
        else if (pTargetEnt->GetIsTypePed())
            // 3: BONE_SPINE1
            ((CPed *)pTargetEnt)->GetBonePosition(vecShotDestination, BONETAG_SPINE1, false);
        else
            vecShotDestination = pTargetEnt->GetPosition();

        vecShotVector = vecShotDestination - vecShotOrigin;
        vecShotVector.Normalise();
    }
    else if (pEntity == FindPlayerPed(-1) && TheCamera.Cams[0].Using3rdPersonMouseCam())
    {
        CVector vecStartPos;
        TheCamera.Find3rdPersonCamTargetVector(pWeaponInfo->GetWeaponRange(), vecShotOrigin, vecStartPos,
                                               vecShotDestination);

        vecShotVector = vecShotDestination - vecStartPos;
        vecShotVector = vecShotVector / pWeaponInfo->GetWeaponRange();
    }
    else
    {
        // the original's degrees-to-radians factor is 0x3c8efa0c, a few ULPs below PI / 180.0f; its spelling is unknown
        vecShotVector.x = -sinf(fShotHeading * 0.017453216f);
        vecShotVector.y = cosf(fShotHeading * 0.017453216f);
        vecShotVector.z = 0.0f;

        if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->GetPlayerData())
        {
            vecShotVector.z = -CMaths::Tan(((CPed *)pEntity)->GetPlayerData()->m_fLookPitch);
            vecShotVector.Normalise();
        }

        vecShotDestination = vecShotOrigin + vecShotVector;
    }

    CShotInfo::AddShot(pEntity, m_eWeaponType, vecShotOrigin, vecShotDestination);

    DoWeaponEffect(vecShotOrigin, vecShotVector);

    if (m_eWeaponType == WEAPONTYPE_FLAMETHROWER && (CGeneral::GetRandomNumber() & 3) == 2)
    {
        if (CCreepingFire::TryToStartFireAtCoors(vecShotVector * CGeneral::GetRandomNumberInRange(3.5f, 6.0f) +
                                                     vecShotOrigin + CVector(0.0f, 0.0f, 0.5f),
                                                 0, true, false, 2.3f))
        {
            CStats::IncrementStat(FIRES_STARTED, 1.0f);
        }
    }

    CCrime::ReportCrime(CRIME_POSSESSION_GUN, NULL, (CPed *)pEntity);

    return true;
}

bool CWeapon::LaserScopeDot(CVector *ScreenCoords, float *fScale)
{
    CVector vecShotVector, vecShotOrigin, vecPos;
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    float fRange = pWeaponInfo->GetWeaponRange();

    vecShotOrigin = TheCamera.Cams[TheCamera.ActiveCam].Front * 0.5f + TheCamera.Cams[TheCamera.ActiveCam].Source;
    vecShotVector = TheCamera.Cams[TheCamera.ActiveCam].Front;
    vecShotVector.Normalise();
    vecShotVector *= fRange;
    vecShotVector += vecShotOrigin;

    if (CWorld::ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, true, true, true, true, false,
                                   false, false, false))
    {
        RwV3d ScreenPos = colPoint.GetPosition();
        float ScaleX, ScaleY;

        if (CSprite::CalcScreenCoors(colPoint.GetPosition(), &ScreenPos, &ScaleX, &ScaleY, true, true))
        {
            ScreenCoords->x = ScreenPos.x;
            ScreenCoords->y = ScreenPos.y;
            ScreenCoords->z = ScreenPos.z;
            *fScale = ScaleX / 20.0f;

            CCoronas::RegisterCorona((u_native)this + 7, NULL, 128, 0, 0, 255, colPoint.GetPosition(), 1.2f, 50.0f,
                                     CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_ON, 0.0f, false, 1.5f, false, 15.0f, false,
                                     false);
            return true;
        }
    }
    return false;
}

bool CWeapon::FireSniper(CPed *pEntity, CEntity *pTargetEnt, CVector *pTargetPosn)
{
    CWeaponInfo *pWeaponInfo;
    CVector vecShotVelocity, vecShotOrigin;
    bool bFiredByPlayer = false;

    if (pEntity == FindPlayerPed(-1))
    {
        bFiredByPlayer = true;

        if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS))
            return false;
    }

    pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    vecShotOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;
    vecShotVelocity = TheCamera.Cams[TheCamera.ActiveCam].Front;

    if (DotProduct(TheCamera.Cams[TheCamera.ActiveCam].Front, CVector(0.0f, -0.9894f, 0.145f)) > 0.997f)
    {
        CCoronas::MoonSize = (CCoronas::MoonSize + 1) & 7;
    }

    vecShotVelocity.Normalise();
    vecShotVelocity *= 16.0f;

    CBulletInfo::AddBullet(pEntity, m_eWeaponType, vecShotOrigin, vecShotVelocity);

    if (pEntity->GetPedType() == PEDTYPE_PLAYER1 || pEntity->GetPedType() == PEDTYPE_PLAYER2)
    {
        CPad::GetPad(pEntity->GetPedType())
            ->StartShake_Distance(FIRED_PAD_SHAKE_DURATION, FIRED_PAD_SHAKE_FREQUENCY,
                                  FindPlayerPed(-1)->GetPosition().x, FindPlayerPed(-1)->GetPosition().y,
                                  FindPlayerPed(-1)->GetPosition().z);

        CamShakeNoPos(&TheCamera, 0.2f);
    }

    if (pEntity->GetIsTypePed())
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pEntity, pEntity);
    else if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->pDriver)
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pEntity, ((CVehicle *)pEntity)->pDriver);

    CEventGunShot eventGunShot(pEntity, vecShotOrigin, vecShotOrigin + vecShotVelocity * 40.0f,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);
    vecShotVelocity.Normalise();
    CEventGunShotWhizzedBy eventGunShotWhizzedBy(pEntity, vecShotOrigin, vecShotOrigin + vecShotVelocity * 40.0f,
                                                 m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED ||
                                                     m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShotWhizzedBy, false);

    g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pEntity);

    return true;
}

bool CWeapon::TakePhotograph(CEntity *pEntity, CVector *cameraPos)
{
    CVector vecShotOrigin, vecShotVelocity;

    if (cameraPos)
    {
        CVector offset;
        FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("camflash", (RwV3d *)cameraPos, NULL, false);
        if (pFxSys)
        {
            pFxSys->PlayAndKill();
        }
    }

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
        return false;

    CPickups::PictureTaken();

    ms_bPhotographHasBeenTaken = true;
    ms_bTakePhoto = true;
    m_nTakePhotoFrames = 2;

    CStats::IncrementStat(PHOTOS_TAKEN, 1.0f);

    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i;
    float Distance, ScaleX, ScaleY;
    RwV3d ScreenCoors, PedCoors, ObjectCoors;
    CColPoint colPoint;
    CEntity *pHitEntity;

    i = pool.GetSize();
    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            Distance = (pPed->GetPosition() - TheCamera.GetPosition()).Magnitude();

            if (Distance < 125.0f)
            {
                // the head
                pPed->GetBonePosition(PedCoors, BONETAG_HEAD, false);

                if (CSprite::CalcScreenCoors(PedCoors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    if (ScreenCoors.x > RsGlobal.screenWidth * 0.1f && ScreenCoors.x < RsGlobal.screenWidth * 0.9f &&
                        ScreenCoors.y > RsGlobal.screenHeight * 0.1f && ScreenCoors.y < RsGlobal.screenHeight * 0.9f)
                    {
                        CVector PullIn;
                        PullIn = TheCamera.GetPosition() - CVector(PedCoors);
                        PullIn.Normalise();
                        PullIn *= 1.5f;
                        PedCoors.x += PullIn.x;
                        PedCoors.y += PullIn.y;
                        PedCoors.z += PullIn.z;

                        if (!CWorld::ProcessLineOfSight(TheCamera.GetPosition() +
                                                            TheCamera.m_cameraMatrix.GetForward() * 2.0f,
                                                        CVector(PedCoors), colPoint, pHitEntity, true, true, true, true,
                                                        true, true, false, false) ||
                            pHitEntity == pPed)
                        {
                            pPed->m_nPedFlags.bHasBeenPhotographed = true;
                        }
                    }
                }
            }
        }
    }

    CObjectPool &obj_pool = CPools::GetObjectPool();
    CObject *pObject;

    i = obj_pool.GetSize();
    while (i--)
    {
        pObject = obj_pool.GetSlot(i);
        if (pObject)
        {
            ObjectCoors = pObject->GetPosition();
            Distance = (CVector(ObjectCoors) - TheCamera.GetPosition()).Magnitude();

            if (Distance < 125.0f)
            {
                if (CSprite::CalcScreenCoors(ObjectCoors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    if (ScreenCoors.x > RsGlobal.screenWidth * 0.1f && ScreenCoors.x < RsGlobal.screenWidth * 0.9f &&
                        ScreenCoors.y > RsGlobal.screenHeight * 0.1f && ScreenCoors.y < RsGlobal.screenHeight * 0.9f)
                    {
                        if (!CWorld::ProcessLineOfSight(TheCamera.GetPosition() +
                                                            TheCamera.m_cameraMatrix.GetForward() * 2.0f,
                                                        CVector(ObjectCoors), colPoint, pHitEntity, true, true, true,
                                                        true, true, true, false, false) ||
                            pHitEntity == pObject)
                        {
                            pObject->m_nObjectFlags.bHasBeenPhotographed = true;
                        }
                    }
                }
            }
        }
    }

    return true;
}

bool CWeapon::FireM16_1stPerson(CPed *pEntity)
{
    CWeaponInfo *pWeaponInfo;
    CVector vecShotTarget, vecShotOrigin, HeliCollCoors;
    CColPoint colPoint;
    CEntity *pHitEntity;
    CVector2D vec2DShotVector;

    if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS))
        return false;

    pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    vecShotOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;
    vecShotTarget = vecShotOrigin + TheCamera.Cams[TheCamera.ActiveCam].Front * 3.0f * pWeaponInfo->GetWeaponRange();

    CWorld::bIncludeDeadPeds = true;
    CWorld::bIncludeCarTyres = true;
    CWorld::bIncludeBikers = true;
    CWorld::pIgnoreEntity = pEntity;
    if (ProcessLineOfSight(vecShotOrigin, vecShotTarget, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false))
    {
        CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, m_eWeaponType, vecShotOrigin, vecShotTarget);
    }
    CWorld::bIncludeDeadPeds = false;
    CWorld::bIncludeCarTyres = false;
    CWorld::bIncludeBikers = false;
    CWorld::pIgnoreEntity = NULL;

    if (pHitEntity)
    {
        if ((colPoint.GetPosition() - vecShotOrigin).Magnitude2D() >
            TargetWeaponRangeMultiplier(pHitEntity, pEntity) * pWeaponInfo->GetWeaponRange())
        {
            pHitEntity = NULL;
        }
    }

    DoBulletImpact(pEntity, pHitEntity, &vecShotOrigin, &vecShotTarget, &colPoint, 0);

    int32 nHeliDamage = 4;  // unused: the value is the DWARF's; where the original used it isn't known

    if (pEntity->GetPedType() == PEDTYPE_PLAYER1 || pEntity->GetPedType() == PEDTYPE_PLAYER2)
    {
        float fCameraShakeMult;
        if (m_eWeaponType == WEAPONTYPE_AK47)
            fCameraShakeMult = 0.00015f;
        else if (m_eWeaponType == WEAPONTYPE_M4)
            fCameraShakeMult = 0.0003f;
        else
            fCameraShakeMult = 0.0002f;

        if (FindPlayerPed(-1)->m_nPedFlags.bIsDucking || FindPlayerPed(-1)->m_pAttachToEntity)
            fCameraShakeMult *= 0.3f;

        TheCamera.Cams[TheCamera.ActiveCam].Beta += fCameraShakeMult * ((CGeneral::GetRandomNumber() & 127) - 64);
        TheCamera.Cams[TheCamera.ActiveCam].Alpha += fCameraShakeMult * ((CGeneral::GetRandomNumber() & 127) - 64);

        uint8 nFreq = 130 + MIN(1.0, MAX(0.0, (20.0 - pWeaponInfo->GetWeaponFiringRate()) / 80.0)) * 80.0;
        uint16 nLength = CTimer::GetTimeStep() * 20000.0f / nFreq;
        CPad::GetPad(pEntity->GetPedType())->StartShake(nLength, nFreq, 0);
    }

    return true;
}

void CWeapon::SetUpPelletCol(int nNumPellets, CEntity *pEntity, CEntity *pHitEntity, CVector &vecStart,
                             CColPoint &colPoint, CMatrix &testMat)
{
    if (ms_PelletTestCol.GetCollisionData() == NULL)
    {
        ms_PelletTestCol.AllocateData(0, 0, MAX_SHOTGUN_PELLETS, 0, 0, false);

        ms_PelletTestCol.m_level = 0;
        ms_PelletTestCol.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
        ms_PelletTestCol.SetBoundRadius(1.0f);
    }

    CCollisionData *pColData = ms_PelletTestCol.GetCollisionData();
    CVector vecShot = colPoint.GetPosition() - vecStart;

    float fRad = PELLET_COL_SCALE_RATIO_MULT * CWorld::fWeaponSpreadRate * vecShot.Magnitude();

    CVector vecPos(0.0f, -fRad, 0.0f);
    pColData->m_pLineArray[0].m_vecStart = vecPos;
    vecPos.y = fRad;
    pColData->m_pLineArray[0].m_vecEnd = vecPos;

    for (int i = 1; i < nNumPellets; i++)
    {
        float fAngle = CGeneral::GetRandomNumberInRange(-PI, PI);
        float fMag = CGeneral::GetRandomNumberInRange(fRad * 0.2f, fRad);

        vecPos.x = CMaths::Cos(fAngle) * fMag;
        vecPos.y = fRad * -2.0f;
        vecPos.z = CMaths::Sin(fAngle) * fMag;
        pColData->m_pLineArray[i].m_vecStart = vecPos;
        vecPos.y = fRad * 2.0f;
        pColData->m_pLineArray[i].m_vecEnd = vecPos;
    }

    pColData->m_nNoOfLines = nNumPellets;

    ms_PelletTestCol.SetBoundRadius(fRad * 2.5f);
    ms_PelletTestCol.SetBoundBoxMin(CVector(-fRad, fRad * -2.0f, -fRad));
    ms_PelletTestCol.SetBoundBoxMax(CVector(fRad, fRad * 2.0f, fRad));

    if (pHitEntity->GetIsTypeBuilding())
    {
        testMat.GetForward() = -colPoint.GetNormal();
        if (CMaths::Abs(colPoint.GetNormal().x) < 0.9f)
            testMat.GetRight() = CrossProduct(colPoint.GetNormal(), CVector(1.0f, 0.0f, 0.0f));
        else
            testMat.GetRight() = CrossProduct(colPoint.GetNormal(), CVector(0.0f, 1.0f, 0.0f));
    }
    else
    {
        vecShot.Normalise();
        testMat.GetForward() = vecShot;
        if (CMaths::Abs(vecShot.z) > 0.9f)
        {
            if (pEntity->GetIsTypePed())
                testMat.GetRight() = CrossProduct(pEntity->GetMatrix().GetForward(), vecShot);
            else
                testMat.GetRight() = CrossProduct(vecShot, CVector(1.0f, 0.0f, 0.0f));
        }
        else
            testMat.GetRight() = CrossProduct(vecShot, CVector(0.0f, 0.0f, 1.0f));
    }

    testMat.GetRight().Normalise();
    testMat.GetUp() = CrossProduct(testMat.GetRight(), testMat.GetForward());
    testMat.GetTranslate() = colPoint.GetPosition();

    if (!pHitEntity->GetIsTypeBuilding())
        testMat.GetTranslate() += -fRad * testMat.GetForward() * DotProduct(colPoint.GetNormal(), testMat.GetForward());
}

// The non-bike block ends with `vecFlashOrigin = vecShotOrigin;` (the DWARF's vecFlashOrigin has no location: the
// copy leaves no code). It keeps the end of the vecShotVector if/else-if/else from being an empty block, which changes
// the order the branches compute x, y and z in, hence which of vecShotOrigin's components the register allocator
// takes first (x in s0, y in s2, z in s4) and the += before it. The bike block has no such statement (with it the
// bike block no longer matches). The pMatrix lines are `+ nBone`, not `&[nBone]` (the add's column, 43 after the
// call's).
bool CWeapon::FireInstantHitFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes)
{
    // vecShotVector first: the original has vecShotOrigin at sp+0x40 and vecShotVector at sp+0x50 (location lists)
    CVector vecShotVector, vecShotOrigin, vecFlashOrigin;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (pVehicle->pDriver)
        {
            vecShotOrigin = pWeaponInfo->GetWeaponFireOffset();
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pVehicle->pDriver->m_pRwObject);
            int32 nBone = RpHAnimIDGetIndex(pHierarchy, pVehicle->pDriver->m_aPedFrames[PED_HANDR]->boneTag);

            RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;

            RwV3dTransformPoints(&vecShotOrigin, &vecShotOrigin, 1, pMatrix);
            vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();

            if (LeftIsTrue_FalseIsRight)
                vecShotVector = vecShotOrigin - pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
            else if (RightIsTrue_ForceForBikes)
                vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
            else
                vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetForward();
        }
        else
        {
            if (LeftIsTrue_FalseIsRight)
            {
                vecShotOrigin = pVehicle->GetMatrix() * CVector(-pVehicle->GetColModel().GetBoundBoxMax().x - 0.25f,
                                                                pModelInfo->GetFrontSeatPosn().y - 0.05f +
                                                                    (CGeneral::GetRandomNumber() & 255) * 0.001f,
                                                                pModelInfo->GetFrontSeatPosn().z + 0.63f);
                vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
                vecShotVector =
                    pVehicle->GetMatrix() * CVector(-pWeaponInfo->GetWeaponRange(), pModelInfo->GetFrontSeatPosn().y,
                                                    pModelInfo->GetFrontSeatPosn().z + 0.6f);
            }
            else if (RightIsTrue_ForceForBikes)
            {
                vecShotOrigin = pVehicle->GetMatrix() * CVector(pVehicle->GetColModel().GetBoundBoxMax().x + 0.25f,
                                                                pModelInfo->GetFrontSeatPosn().y - 0.18f +
                                                                    (CGeneral::GetRandomNumber() & 255) * 0.001f,
                                                                pModelInfo->GetFrontSeatPosn().z + 0.52f);
                vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
                vecShotVector =
                    pVehicle->GetMatrix() * CVector(pWeaponInfo->GetWeaponRange(), pModelInfo->GetFrontSeatPosn().y,
                                                    pModelInfo->GetFrontSeatPosn().z + 0.5f);
            }
            else
            {
                vecShotOrigin = pVehicle->GetMatrix() * CVector(-0.4f + (CGeneral::GetRandomNumber() & 255) * 0.001f,
                                                                pModelInfo->GetFrontSeatPosn().y +
                                                                    pVehicle->GetColModel().GetBoundBoxMax().y + 0.2f,
                                                                pModelInfo->GetFrontSeatPosn().z + 0.55f);
                vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
                vecShotVector = pVehicle->GetMatrix() *
                                CVector(0.0f, pWeaponInfo->GetWeaponRange(), pModelInfo->GetFrontSeatPosn().z + 0.5f);
            }
        }
    }
    else
    {
        if (RightIsTrue_ForceForBikes)
        {
            vecShotOrigin = pWeaponInfo->GetWeaponFireOffset() * 1.8f;
            vecShotOrigin.z -= 0.1f;
        }
        else
            vecShotOrigin = pWeaponInfo->GetWeaponFireOffset();

        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pVehicle->pDriver->m_pRwObject);
        const int32 nBone = RpHAnimIDGetIndex(pHierarchy, pVehicle->pDriver->m_aPedFrames[PED_HANDR]->boneTag);

        RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;

        RwV3dTransformPoints(&vecShotOrigin, &vecShotOrigin, 1, pMatrix);
        vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();

        if (LeftIsTrue_FalseIsRight)
            vecShotVector = vecShotOrigin - pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
        else if (RightIsTrue_ForceForBikes)
            vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
        else
            vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetForward();

        vecFlashOrigin = vecShotOrigin;
    }

    vecShotVector += CVector((CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f,
                             (CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f,
                             (CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f);

    DoDriveByAutoAiming(FindPlayerPed(-1), pVehicle, &vecShotOrigin, &vecShotVector, false);

    CWeapon::FireInstantHitFromCar2(vecShotOrigin, vecShotVector, pVehicle, pVehicle->pDriver);

    return true;
}

void CWeapon::FireInstantHitFromCar2(CVector vecShotOrigin, CVector vecShotTarget, CVehicle *pVehicle,
                                     CEntity *pShotOwner)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CEntity *pHitEntity = NULL;

    CColPoint colPoint;

    CCrime::ReportCrime(CRIME_POSSESSION_GUN, FindPlayerPed(-1), FindPlayerPed(-1));

    CEventGunShot eventGunShot(pShotOwner ? pShotOwner : pVehicle, vecShotOrigin, vecShotTarget,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);

    g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pShotOwner);

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecShotOrigin, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.25f,
                           0.22f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);

    CWorld::bIncludeBikers = true;
    CWorld::pIgnoreEntity = pVehicle;
    ProcessLineOfSight(vecShotOrigin, vecShotTarget, colPoint, pHitEntity, m_eWeaponType, pShotOwner, true, true, true,
                       true, true, false, false);
    CWorld::ResetLineTestOptions();

    DoBulletImpact(pShotOwner, pHitEntity, &vecShotOrigin, &vecShotTarget, &colPoint, 0);
}

void CWeapon::DoDoomAiming(CEntity *pEntity, CVector *pShotOrigin, CVector *pShotTarget)
{
    CEntity *ppResults[16];
    int16 nNum, i, BestOne;
    float BestDist, Dist;
    float ShotDist, TargetDist, TargetZ;
    float HorizontalDist, VerticalDist;

    CWorld::FindObjectsInRange(*pShotOrigin, (*pShotTarget - *pShotOrigin).Magnitude(), true, &nNum, 15, ppResults,
                               false, true, true, false, false);

    BestDist = AIM_NO_TARGET_DIST;
    for (i = 0; i < nNum; i++)
    {
        if (ppResults[i] != pEntity && ((CPed *)pEntity)->CanSeeEntity(ppResults[i], PI / 8.0f))
        {
            if (ppResults[i]->GetStatus() != STATUS_WRECKED && ppResults[i]->GetStatus() != STATUS_TRAIN_MOVING &&
                ppResults[i]->GetStatus() != STATUS_TRAIN_NOT_MOVING)
            {
                bool bIgnore = false;

                HorizontalDist = CMaths::Sqrt((pEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) *
                                                  (pEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) +
                                              (pEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty) *
                                                  (pEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty));
                VerticalDist = ABS(pEntity->GetMatrix().tz - ppResults[i]->GetMatrix().tz);

                if (VerticalDist * 1.5f < HorizontalDist && !bIgnore)
                {
                    Dist = CMaths::Sqrt(HorizontalDist * HorizontalDist + VerticalDist * VerticalDist);
                    if (Dist < BestDist)
                    {
                        BestDist = Dist;
                        BestOne = i;
                    }
                }
            }
        }
    }

    if (BestDist < AIM_TARGET_FOUND_DIST)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        if (!CWorld::ProcessLineOfSight(*pShotOrigin, ppResults[BestOne]->GetPosition(), colPoint, pHitEntity, true,
                                        false, false, false, false, false, false, true))
        {
            ShotDist = CMaths::Sqrt((pShotTarget->x - pShotOrigin->x) * (pShotTarget->x - pShotOrigin->x) +
                                    (pShotTarget->y - pShotOrigin->y) * (pShotTarget->y - pShotOrigin->y));
            TargetDist = CMaths::Sqrt((ppResults[BestOne]->GetPosition().x - pShotOrigin->x) *
                                          (ppResults[BestOne]->GetPosition().x - pShotOrigin->x) +
                                      (ppResults[BestOne]->GetPosition().y - pShotOrigin->y) *
                                          (ppResults[BestOne]->GetPosition().y - pShotOrigin->y));
            TargetZ = ppResults[BestOne]->GetPosition().z + 0.3f;

            if (ppResults[BestOne]->GetIsTypePed() && ((CPed *)ppResults[BestOne])->m_nPedFlags.bIsDucking)
                TargetZ -= 0.8f;

            pShotTarget->z = pShotOrigin->z + (TargetZ - pShotOrigin->z) * (ShotDist / TargetDist);
        }
    }
}

void CWeapon::DoTankDoomAiming(CEntity *pTankEntity, CEntity *pDriverEntity, CVector *pShotOrigin, CVector *pShotTarget)
{
    CEntity *ppResults[16];
    int16 nNum, i, BestOne;
    float BestDist = AIM_NO_TARGET_DIST, Dist;
    float ShotDist, TargetDist, TargetZ;
    float HorizontalDist, VerticalDist;
    float ShotLength, ShotGoingUpPerMeter;
    CVector FlatOrigin, FlatTarget, FlatPoint;

    FlatOrigin = *pShotOrigin;
    FlatOrigin.z = 0.0f;
    FlatTarget = *pShotTarget;
    FlatTarget.z = 0.0f;

    ShotLength = (*pShotTarget - *pShotOrigin).Magnitude();

    CWorld::FindObjectsInRange(*pShotOrigin, ShotLength, true, &nNum, 15, ppResults, false, true, false, false, false);

    ShotGoingUpPerMeter = (pShotTarget->z - pShotOrigin->z) / ShotLength;

    for (i = 0; i < nNum; i++)
    {
        if (ppResults[i] != pTankEntity && ppResults[i] != pDriverEntity &&
            ppResults[i]->GetStatus() != STATUS_TRAIN_MOVING && ppResults[i]->GetStatus() != STATUS_TRAIN_NOT_MOVING &&
            !(ppResults[i]->GetIsTypeVehicle() && ((CVehicle *)ppResults[i])->m_nPhysicalFlags.bRenderScorched))
        {
            HorizontalDist = CMaths::Sqrt((pTankEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) *
                                              (pTankEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) +
                                          (pTankEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty) *
                                              (pTankEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty));
            VerticalDist = ABS(pTankEntity->GetMatrix().tz -
                               (ppResults[i]->GetMatrix().tz + ShotGoingUpPerMeter * HorizontalDist));

            if (VerticalDist * 3.0f < HorizontalDist)
            {
                FlatPoint = ppResults[i]->GetPosition();
                FlatPoint.z = 0.0f;
                if (CCollision::DistToLine(&FlatOrigin, &FlatTarget, &FlatPoint) <
                    ppResults[i]->GetBoundRadius() * 3.0f)
                {
                    Dist = CMaths::Sqrt(HorizontalDist * HorizontalDist + VerticalDist * VerticalDist);
                    if (Dist < BestDist)
                    {
                        BestDist = Dist;
                        BestOne = i;
                    }
                }
            }
        }
    }

    if (BestDist < AIM_TARGET_FOUND_DIST)
    {
        ShotDist = CMaths::Sqrt((pShotTarget->x - pShotOrigin->x) * (pShotTarget->x - pShotOrigin->x) +
                                (pShotTarget->y - pShotOrigin->y) * (pShotTarget->y - pShotOrigin->y));
        TargetDist = CMaths::Sqrt((ppResults[BestOne]->GetPosition().x - pShotOrigin->x) *
                                      (ppResults[BestOne]->GetPosition().x - pShotOrigin->x) +
                                  (ppResults[BestOne]->GetPosition().y - pShotOrigin->y) *
                                      (ppResults[BestOne]->GetPosition().y - pShotOrigin->y));
        TargetZ = ppResults[BestOne]->GetPosition().z + 0.3f;
        pShotTarget->z = pShotOrigin->z + (TargetZ - pShotOrigin->z) * (ShotDist / TargetDist);
    }
}

void CWeapon::DoDriveByAutoAiming(CEntity *pEntity, CVehicle *pVehicle, CVector *pShotOrigin, CVector *pShotTarget,
                                  bool bDoVehicles)
{
    CEntity *ppResults[32];
    int16 nNum, nNumPeds = 0, nNumVehicles = 0, i, BestOne;
    float BestDist = AIM_NO_TARGET_DIST, Dist;
    float fAutoAimAngle, fDistanceLimit, ShotLength, LengthToTarget;

    float radius = (*pShotTarget - *pShotOrigin).Magnitude();

    if (pEntity == NULL)
        return;

    CWorld::FindObjectsInRange(*pShotOrigin, radius, true, &nNumPeds, 16, ppResults, false, false, true, false, false);

    if (bDoVehicles)
    {
        CWorld::FindObjectsInRange(*pShotOrigin, radius, true, &nNumVehicles, 16, &ppResults[nNumPeds], false, true,
                                   false, false, false);
    }

    nNum = nNumPeds + nNumVehicles;

    for (i = 0; i < nNum; i++)
    {
        if (ppResults[i] != pEntity)
        {
            if (ppResults[i]->GetType() == ENTITY_TYPE_PED && (((CPed *)ppResults[i])->GetPedState() == PED_DIE ||
                                                               ((CPed *)ppResults[i])->GetPedState() == PED_DEAD ||
                                                               ((CPed *)ppResults[i])->m_pAttachToEntity == pVehicle))
                continue;

            Dist = CCollision::DistToLine(pShotOrigin, pShotTarget, &ppResults[i]->GetPosition());

            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                LengthToTarget = (ppResults[i]->GetPosition() - pVehicle->GetPosition()).Magnitude();
                if (LengthToTarget < 5.0f)
                    Dist /= 5.0f;
                else
                    Dist /= LengthToTarget;
            }
            else
                Dist += (ppResults[i]->GetPosition() - pEntity->GetPosition()).Magnitude() * 0.15f;

            if (DotProduct(*pShotTarget - *pShotOrigin, ppResults[i]->GetPosition() - *pShotOrigin) > 0.0f &&
                Dist < BestDist)
            {
                BestDist = Dist;
                BestOne = i;
            }
        }
    }

    fAutoAimAngle = pVehicle->GetPlaneGunsAutoAimAngle();

    if (fAutoAimAngle > 0.5f)
        fDistanceLimit = CMaths::Tan(fAutoAimAngle * PI / 180.0f);
    else
        fDistanceLimit = 2.5f;

    if (BestDist < fDistanceLimit)
    {
        ShotLength = (*pShotOrigin - *pShotTarget).Magnitude();
        LengthToTarget = (*pShotOrigin - ppResults[BestOne]->GetPosition()).Magnitude();
        *pShotTarget =
            *pShotOrigin + (ppResults[BestOne]->GetPosition() - *pShotOrigin) * (ShotLength / LengthToTarget);
    }
}

void CWeapon::Reload(CPed *pOwnerPed)
{
    if (m_nAmmoTotal == 0)
        return;

    uint32 nClipSize = 0;
    if (pOwnerPed)
        nClipSize =
            CWeaponInfo::GetWeaponInfo(m_eWeaponType, pOwnerPed->GetWeaponSkill(m_eWeaponType))->GetWeaponAmmo();
    else
        nClipSize = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetWeaponAmmo();

    m_nAmmoInClip = MIN((uint32)m_nAmmoTotal, nClipSize);
}

void CWeapon::Update(CPed *pOwnerPed)
{
    CWeaponInfo *pWeaponInfo;
    if (pOwnerPed)
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, pOwnerPed->GetWeaponSkill(m_eWeaponType));
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    switch (m_eState)
    {
    case WEAPONSTATE_MELEE_MADECONTACT:
        m_eState = WEAPONSTATE_READY;
        StopWeaponEffect();
        break;

    case WEAPONSTATE_FIRING:
        if (pOwnerPed && (m_eWeaponType == WEAPONTYPE_SHOTGUN || m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN))
        {
            uint16 SampleTimer = pWeaponInfo->GetReloadSampleTimeA(pOwnerPed->m_nPedFlags.bIsDucking);

            if (SampleTimer && CTimer::GetPreviousTimeInMilliseconds() < m_nTimer + SampleTimer &&
                CTimer::GetTimeInMilliseconds() >= m_nTimer + SampleTimer)
            {
                pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_A);
            }

            SampleTimer = pWeaponInfo->GetReloadSampleTimeB(pOwnerPed->m_nPedFlags.bIsDucking);

            if (SampleTimer && CTimer::GetPreviousTimeInMilliseconds() < m_nTimer + SampleTimer &&
                CTimer::GetTimeInMilliseconds() >= m_nTimer + SampleTimer)
            {
                pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_B);
            }
        }

        if (CTimer::GetTimeInMilliseconds() > m_nTimer)
        {
            if (pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE && m_nAmmoTotal == 0)
                m_eState = WEAPONSTATE_OUT_OF_AMMO;
            else
                m_eState = WEAPONSTATE_READY;
        }
        break;

    case WEAPONSTATE_RELOADING:
        if (pOwnerPed && m_eWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
        {
            bool bForceUseAnim = false;
            CAnimBlendAssociation *pReloadAnim = NULL;

            if (pWeaponInfo->GetReloadAnim() &&
                !(CWorld::Players[CWorld::PlayerInFocus].FastReload && pOwnerPed->IsPlayer()))
            {
                pReloadAnim =
                    RpAnimBlendClumpGetAssociation((RpClump *)pOwnerPed->m_pRwObject, pWeaponInfo->GetReloadAnim());
                if (pReloadAnim == NULL)
                    pReloadAnim = RpAnimBlendClumpGetAssociation((RpClump *)pOwnerPed->m_pRwObject,
                                                                 pWeaponInfo->GetCrouchReloadAnim());

                if (pOwnerPed->GetPedIntelligence()->GetTaskUseGun())
                    bForceUseAnim = true;
            }

            if (pReloadAnim)
            {
                float fSampleTime = pWeaponInfo->GetReloadSampleTimeA(pOwnerPed->m_nPedFlags.bIsDucking) * 0.001f;
                if (pReloadAnim->GetCurrentTime() >= fSampleTime &&
                    pReloadAnim->GetCurrentTime() - pReloadAnim->GetTimeStep() < fSampleTime)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_A);
                }

                fSampleTime = pWeaponInfo->GetReloadSampleTimeB(pOwnerPed->m_nPedFlags.bIsDucking) * 0.001f;
                if (pReloadAnim->GetCurrentTime() >= fSampleTime &&
                    pReloadAnim->GetCurrentTime() - pReloadAnim->GetTimeStep() < fSampleTime)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_B);
                }

                if (CTimer::GetTimeInMilliseconds() > m_nTimer &&
                    pReloadAnim->GetCurrentTime() / pReloadAnim->GetTotalTime() < 0.9f)
                {
                    m_nTimer = CTimer::GetTimeInMilliseconds();
                }
            }
            else if (bForceUseAnim)
            {
                if (CTimer::GetTimeInMilliseconds() > m_nTimer)
                    m_nTimer = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                UInt32 CurrentTimer = m_nTimer - pWeaponInfo->GetWeaponReloadTime();
                uint16 SampleTimer = pWeaponInfo->GetReloadSampleTimeA(pOwnerPed->m_nPedFlags.bIsDucking);

                if (SampleTimer && CTimer::GetPreviousTimeInMilliseconds() < CurrentTimer + SampleTimer &&
                    CTimer::GetTimeInMilliseconds() >= CurrentTimer + SampleTimer)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_A);
                }

                SampleTimer = pWeaponInfo->GetReloadSampleTimeB(pOwnerPed->m_nPedFlags.bIsDucking);

                if (SampleTimer && CTimer::GetPreviousTimeInMilliseconds() < CurrentTimer + SampleTimer &&
                    CTimer::GetTimeInMilliseconds() >= CurrentTimer + SampleTimer)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_B);
                }
            }
        }

        if (CTimer::GetTimeInMilliseconds() > m_nTimer)
        {
            Reload(pOwnerPed);
            m_eState = WEAPONSTATE_READY;
        }
        // fall through
    case WEAPONSTATE_OUT_OF_AMMO:
        StopWeaponEffect();
        break;
    default:
        StopWeaponEffect();
        break;
    }
}

void CWeapon::StaticUpdate()
{
    if (ms_bTakePhoto || m_nTakePhotoFrames > 0)
    {
        m_nTakePhotoFrames = CMaths::Max(m_nTakePhotoFrames - 1, 0.0f);

        if (m_nTakePhotoFrames == 0)
            ms_bTakePhoto = false;
    }
}

void FireOneInstantHitRound(CVector *pStartCoors, CVector *pEndCoors, Int32 Damage)
{
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    CPed *pHitPed;

    CVector Temp;

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, *pStartCoors, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.25f, 0.22f,
                           0.0f, CPointLights::FOGEFF_OFF, false, NULL);

    CWorld::ProcessLineOfSight(*pStartCoors, *pEndCoors, colPoint, pHitEntity, true, true, true, true, true, true,
                               false, false);

    if (pHitEntity)
        CBulletTraces::AddTrace(pStartCoors, &colPoint.GetPosition(), 0.02f, 750, 150);
    else
        CBulletTraces::AddTrace(pStartCoors, pEndCoors, 0.02f, 750, 150);

    if (pHitEntity)
    {
        if (pHitEntity->GetIsTypePed())
        {
            pHitPed = (CPed *)pHitEntity;
            int32 nPedState = pHitPed->GetPedState();
            if (!(nPedState == PED_DIE || nPedState == PED_DEAD))
            {
                CVector vecSpatter;
                CVector vecTarget = pHitPed->GetPosition();
                CVector2D vec2DPedDist(pStartCoors->x - vecTarget.x, pStartCoors->y - vecTarget.y);
                int32 dir = pHitPed->GetLocalDirection(vec2DPedDist);
                CAnimBlendAssociation *pNewAnim;
                AnimationId koBaseAnim = ANIM_STD_KO_FRONT;  // unused: the value is the DWARF's (15)

                pNewAnim = CAnimManager::AddAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                      (AnimationId)(ANIM_STD_HITBYGUN_FRONT + dir));
                pNewAnim->SetBlendAmount(0.0f);
                pNewAnim->SetBlendDelta(8.0f);

                CWeapon::GenerateDamageEvent(pHitPed, NULL, WEAPONTYPE_UZI_DRIVEBY, Damage,
                                             (ePedPieceTypes)colPoint.GetPieceTypeB(), dir);
            }
        }
        else if (pHitEntity->GetIsTypeVehicle())
        {
            ((CVehicle *)pHitEntity)
                ->InflictDamage(NULL, WEAPONTYPE_MICRO_UZI, (float)Damage, CVector(0.0f, 0.0f, 0.0f));
        }

        CVector vBulletPath = *pEndCoors - *pStartCoors;
        vBulletPath.Normalise();
        float fDotP = DotProduct(vBulletPath, colPoint.GetNormal());
        if (fDotP < 0.0f)
        {
            float fAngleOfIncidence = CMaths::ASin(-fDotP) * 180.0f / PI;
            AudioEngine.ReportBulletHit(pHitEntity, colPoint.GetSurfaceTypeB(), colPoint.GetPosition(),
                                        fAngleOfIncidence);
        }
    }
    else
    {
        float WaterLevel;
        CVector SplashPoint;
        if (CWaterLevel::GetWaterLevel(pEndCoors->x, pEndCoors->y, pEndCoors->z + 10.0f, &WaterLevel, true, NULL))
        {
            SplashPoint = *pEndCoors;
            SplashPoint.z = WaterLevel;
            AudioEngine.ReportBulletHit(NULL, SURFACE_TYPE_WATER_SHALLOW, SplashPoint, 0.0f);
        }
    }
}

bool CWeapon::IsTypeMelee() const
{
    return CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_MELEE;
}

bool CWeapon::IsType2Handed()
{
    switch (m_eWeaponType)
    {
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_FLAMETHROWER:
        return true;
    default:
        return false;
    }
}

bool CWeapon::IsTypeProjectile()
{
    switch (m_eWeaponType)
    {
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_TEARGAS:
    case WEAPONTYPE_MOLOTOV:
    case WEAPONTYPE_FREEFALL_BOMB:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        return true;
    default:
        return false;
    }
}

bool CWeapon::CanBeUsedFor2Player()
{
    return CanBeUsedFor2Player(m_eWeaponType);
}

bool CWeapon::CanBeUsedFor2Player(eWeaponType WeaponType)
{
    switch (WeaponType)
    {
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_ROCKET:
    case WEAPONTYPE_ROCKET_HS:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
    case WEAPONTYPE_PARACHUTE:
        return false;
    default:
        return true;
    }
}

// nAnimIds' slots: the left, right and forward drive-by animations
enum
{
    DB_LHS,
    DB_RHS,
    DB_FWD,
};

void CVehicle::DoDriveByShootings()
{
    CPlayerPed *pPlayerPed = (CPlayerPed *)pDriver;
    if (pPlayerPed == NULL)
        return;

    CPlayerInfo *pPlayer = pPlayerPed->GetPlayerInfoForThisPlayerPed();
    if (pPlayer == NULL || !pPlayer->bCanDoDriveBy)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    if (pPad == NULL)
        return;

    CWeapon *pWeapon = pPlayerPed->GetWeapon();

    if (CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot != WEAPONSLOT_TYPE_SMG)
        return;

    AnimationId nAnimIds[3];
    AssocGroupId nAnimGroup = ANIM_STD_PED;

    bool bCanShootFwd = false;

    if (GetRideAnimData())
    {
        bCanShootFwd = true;
        nAnimGroup = GetRideAnimData()->m_animGroup;
        nAnimIds[DB_LHS] = ANIM_BIKE_DRIVEBY_LHS;
        nAnimIds[DB_RHS] = ANIM_BIKE_DRIVEBY_RHS;
        nAnimIds[DB_FWD] = ANIM_BIKE_DRIVEBY_FORWARD;
    }
    else if (m_nVehicleFlags.bLowVehicle)
    {
        // no forward drive-by in cars (bCanShootFwd stays false)
        nAnimIds[DB_LHS] = ANIM_STD_CAR_DRIVEBY_LEFT_LO;
        nAnimIds[DB_RHS] = ANIM_STD_CAR_DRIVEBY_RIGHT_LO;
        nAnimIds[DB_FWD] = ANIM_STD_NUM;
    }
    else
    {
        nAnimIds[DB_LHS] = ANIM_STD_CAR_DRIVEBY_LEFT;
        nAnimIds[DB_RHS] = ANIM_STD_CAR_DRIVEBY_RIGHT;
        nAnimIds[DB_FWD] = ANIM_STD_NUM;
    }

    bool bFireWeapon = false;

    if (GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        if (pPad->GetCarGunFired(bCanShootFwd, false) == 1)
            bFireWeapon = true;
    }
    else if (pPad->GetCarGunFired(bCanShootFwd, false))
        bFireWeapon = true;

    pWeapon->Update(NULL);

    bool bLookLeft = false;
    bool bLookRight = false;
    CAnimBlendAssociation *pAnim = NULL;

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN || TheCamera.m_bObbeCinematicCarCamOn ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        if (pPad->GetLookLeft(true))
            bLookLeft = true;
        if (pPad->GetLookRight(true))
            bLookRight = true;
    }
    else
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].LookingLeft)
            bLookLeft = true;
        if (TheCamera.Cams[TheCamera.ActiveCam].LookingRight)
            bLookRight = true;
    }

    if (((bCanShootFwd && bFireWeapon) || (!bCanShootFwd && (bLookLeft || bLookRight))) && pWeapon->m_nAmmoTotal > 0)
    {
        if (bLookLeft)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_LHS]);
            if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f)
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, nAnimGroup, nAnimIds[DB_LHS],
                                                     16.0f);
        }
        else if (bLookRight)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_RHS]);
            if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f)
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, nAnimGroup, nAnimIds[DB_RHS],
                                                     16.0f);
        }
        else if (bCanShootFwd)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_FWD]);
            if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f)
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, nAnimGroup, nAnimIds[DB_FWD],
                                                     16.0f);
        }

        if (pAnim == NULL || (!pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && pAnim->GetBlendAmount() > 0.99f))
        {
            if (bFireWeapon)
            {
                if (CTimer::GetTimeInMilliseconds() > pWeapon->m_nTimer)
                {
                    pWeapon->FireFromCar(this, bLookLeft, bLookRight);
                    pWeapon->m_nTimer = CTimer::GetTimeInMilliseconds() + 70;

                    pPlayerPed->DoGunFlash(250, false);
                }
            }
        }
    }
    else
    {
        pWeapon->Reload(NULL);

        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_LHS]);
        if (pAnim)
            pAnim->SetBlendDelta(-8.0f);

        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_RHS]);
        if (pAnim)
            pAnim->SetBlendDelta(-8.0f);

        if (bCanShootFwd)
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_FWD]);
        if (pAnim)
            pAnim->SetBlendDelta(-8.0f);
    }
}

void CVehicle::DoFixedMachineGuns()
{
    if (TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
        return;

    CPad *pPad = CPad::GetPad(0);
    if (pDriver && pDriver->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    if (pPad->GetCarGunFired(false, false) && !m_nVehicleFlags.bGunSwitchedOff)
        FireFixedMachineGuns();
    else
    {
        if (CTimer::GetTimeInMilliseconds() > TimeOfLastShotFired + FIXED_GUNS_RELOAD_TIME_MS)
            AmmoInClip = FIXED_GUNS_CLIP_SIZE;
    }
}

void CVehicle::FireFixedMachineGuns()
{
    CVector Temp, StartCoors, EndCoors;

    if (CTimer::GetTimeInMilliseconds() > TimeOfLastShotFired + FIXED_GUNS_FIRING_RATE_MS)
    {
        float ForwardX, ForwardY, Length;

        ForwardX = GetMatrix().GetForward().x;
        ForwardY = GetMatrix().GetForward().y;
        Length = MAX(CMaths::Sqrt(ForwardX * ForwardX + ForwardY * ForwardY), 0.1f);
        ForwardX /= Length;
        ForwardY /= Length;

        TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();

        Temp = CVector(2.0f, 2.5f, 1.0f);
        StartCoors = GetMatrix() * Temp;
        EndCoors = StartCoors + CVector(ForwardX * FIXED_GUNS_RANGE, ForwardY * FIXED_GUNS_RANGE, 0.0f);
        EndCoors += CVector(((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.02f);
        CWeapon::DoTankDoomAiming(this, pDriver, &StartCoors, &EndCoors);
        FireOneInstantHitRound(&StartCoors, &EndCoors, FIXED_GUNS_DAMAGE);

        Temp = CVector(-2.0f, 2.5f, 1.0f);
        StartCoors = GetMatrix() * Temp;
        EndCoors = StartCoors + CVector(ForwardX * FIXED_GUNS_RANGE, ForwardY * FIXED_GUNS_RANGE, 0.0f);
        EndCoors += CVector(((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.02f);
        CWeapon::DoTankDoomAiming(this, pDriver, &StartCoors, &EndCoors);
        FireOneInstantHitRound(&StartCoors, &EndCoors, FIXED_GUNS_DAMAGE);

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE_PLANE, WEAPONTYPE_M4, this);

        if (FindPlayerVehicle(-1, false) == this)
            CHaptics::PlayEffect(1, HAPTIC_EFFECT_FIXED_MACHINE_GUNS);

        AmmoInClip--;
        if (AmmoInClip == 0)
        {
            AmmoInClip = FIXED_GUNS_CLIP_SIZE;
            TimeOfLastShotFired = CTimer::GetTimeInMilliseconds() + FIXED_GUNS_RELOAD_TIME_MS;
        }
    }
}

bool CWeapon::HasWeaponAmmoToBeUsed()
{
    switch (m_eWeaponType)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_BASEBALLBAT:
#ifdef SAMP_BUILD
    case WEAPONTYPE_SHOVEL:
    case WEAPONTYPE_POOL_CUE:
    case WEAPONTYPE_CANE:
#endif
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_PARACHUTE:
        return true;
    default:
        return m_nAmmoTotal != 0;
    }
}

void CWeapon::CheckForShootingVehicleOccupant(CEntity **ppHitEntity, CColPoint *pColPoint, eWeaponType nWeaponType,
                                              const CVector &vecShotStart, const CVector &vecShotEnd)
{
    CColPoint TempColPoint;

    bool bHitAPedInAVehicle = false;
    CVehicle *pHitVehicle;

    CColLine BulletLine;
    CColSphere HeadSphere;
    float CollisionRatio;

    UInt16 passenger_loop;

    if (!(*ppHitEntity)->GetIsTypeVehicle())
        return;

    pHitVehicle = (CVehicle *)*ppHitEntity;

    TempColPoint = *pColPoint;

    CollisionRatio = 1.0f;

    BulletLine = CColLine(vecShotStart, vecShotEnd);

    if (pHitVehicle->pDriver && pHitVehicle->pDriver->m_nPedFlags.bCanBeShotInVehicle)
    {
        CVector vec(0.0f, 0.0f, 0.0f);
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pHitVehicle->pDriver->m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, pHitVehicle->pDriver->m_aPedFrames[PED_HEAD]->boneTag);

        RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];

        RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

        HeadSphere.Set(0.2f, CVector(vec.x, vec.y, vec.z + 0.1f), 0, PED_SPHERE_HEAD, 255);

        if (CCollision::ProcessLineSphere(BulletLine, HeadSphere, *pColPoint, CollisionRatio))
        {
            *ppHitEntity = pHitVehicle->pDriver;
            bHitAPedInAVehicle = true;
        }
    }

    for (passenger_loop = 0; passenger_loop < 8; passenger_loop++)
    {
        if (pHitVehicle->pPassengers[passenger_loop] &&
            pHitVehicle->pPassengers[passenger_loop]->m_nPedFlags.bCanBeShotInVehicle)
        {
            CVector vec(0.0f, 0.0f, 0.0f);
            RpHAnimHierarchy *pHierarchy =
                GetAnimHierarchyFromSkinClump((RpClump *)pHitVehicle->pPassengers[passenger_loop]->m_pRwObject);
            int32 nBone = RpHAnimIDGetIndex(pHierarchy,
                                            pHitVehicle->pPassengers[passenger_loop]->m_aPedFrames[PED_HEAD]->boneTag);

            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];

            RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

            HeadSphere.Set(0.2f, CVector(vec.x, vec.y, vec.z + 0.1f), 0, PED_SPHERE_HEAD, 255);

            if (CCollision::ProcessLineSphere(BulletLine, HeadSphere, *pColPoint, CollisionRatio))
            {
                *ppHitEntity = pHitVehicle->pPassengers[passenger_loop];
                bHitAPedInAVehicle = true;
            }
        }
    }

    if (pHitVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        DotProduct(vecShotEnd - vecShotStart, pHitVehicle->GetMatrix().GetForward()) < 0.0f &&
        (DotProduct(vecShotEnd - vecShotStart, pHitVehicle->GetMatrix().GetUp()) <= 0.0f ||
         pHitVehicle->m_nVehicleFlags.bIsBig))
    {
        CColModel &VehicleCol = pHitVehicle->GetColModel();
        CCollisionData *pColData = VehicleCol.GetCollisionData();

        if (pColData->m_nNoOfTriangles > 0)
        {
            bool bHitWindScreen = false;

            CMatrix &matA = pHitVehicle->GetMatrix();
            CMatrix matBA(Invert(matA, matBA));

            BulletLine.m_vecStart = matBA * BulletLine.m_vecStart;
            BulletLine.m_vecEnd = matBA * BulletLine.m_vecEnd;

            CCollision::CalculateTrianglePlanes(&VehicleCol);
            for (int16 i = 0; i < pColData->m_nNoOfTriangles; i++)
            {
                if (g_surfaceInfos.IsGlass(pColData->m_pTriangleArray[i].m_nSurfaceType))
                {
                    if (CCollision::TestLineTriangle(BulletLine, pColData->m_pTriCompressedVectorArray,
                                                     pColData->m_pTriangleArray[i], pColData->m_pTrianglePlaneArray[i]))
                    {
                        bHitWindScreen = true;
                        break;
                    }
                }
            }

            if (bHitWindScreen)
            {
                CAutomobile *pCar = (CAutomobile *)pHitVehicle;
                if (pCar->Damage.ProgressPanelDamage(WINDSCREEN_PANEL))
                {
                    if (pCar->Damage.GetPanelStatus(WINDSCREEN_PANEL) == DT_PANEL_BASHED2)
                        pCar->Damage.ProgressPanelDamage(WINDSCREEN_PANEL);
                    pCar->SetPanelDamage(WINDSCREEN_PANEL, true);
                }
            }
        }
    }

    if (!bHitAPedInAVehicle)
    {
        *ppHitEntity = pHitVehicle;
        *pColPoint = TempColPoint;
    }
}

bool CWeapon::ProcessLineOfSight(const CVector &vecShotOrigin, const CVector &vecShotVector, CColPoint &colPoint,
                                 CEntity *&pHitEntity, eWeaponType WeaponType, CEntity *pOwner, bool bCheckBuildings,
                                 bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                 bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    CBirds::HandleGunShot(&vecShotOrigin, &vecShotVector);
    CShadows::GunShotSetsOilOnFire(&vecShotOrigin, &vecShotVector);

    return CWorld::ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, bCheckBuildings,
                                      bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, false,
                                      bIgnoreSomeObjectsForCamera, true);
}

CEntity *CWeapon::FindNearestTargetEntityWithScreenCoors(float ScreenX, float ScreenY, float fRange, CVector vecSource,
                                                         float *pTargetScreenX, float *pTargetScreenY)
{
    CVector ScreenCoords;
    CEntity *pResult = NULL;
    float TestDist = RsGlobal.screenWidth / 15.0f, ScaleX, ScaleY, Distance;

    ScreenX = (ScreenX + 1.0f) * 0.5f * RsGlobal.screenWidth;
    ScreenY = (ScreenY + 1.0f) * 0.5f * RsGlobal.screenHeight;

    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    Int32 i = PedPool.GetSize();

    bool freeRoaming2PlayerMode = false;

    if (!strcmp(CTheScripts::CurrentMissionName(), "run_co") || !strcmp(CTheScripts::CurrentMissionName(), "run_de") ||
        !strcmp(CTheScripts::CurrentMissionName(), "run_ls") || !strcmp(CTheScripts::CurrentMissionName(), "run_lv") ||
        !strcmp(CTheScripts::CurrentMissionName(), "run_sf"))
        freeRoaming2PlayerMode = true;

    while (i--)
    {
        pPed = PedPool.GetSlot(i);
        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle)
        {
            if (CDarkel::ThisPedShouldBeKilledForFrenzy(pPed) || freeRoaming2PlayerMode)
            {
                if (CSprite::CalcScreenCoors(pPed->GetPosition(), &ScreenCoords, &ScaleX, &ScaleY, true, true))
                {
                    Distance = CMaths::Sqrt((ScreenCoords.x - ScreenX) * (ScreenCoords.x - ScreenX) +
                                            (ScreenCoords.y - ScreenY) * (ScreenCoords.y - ScreenY));

                    if (Distance < TestDist && (pPed->GetPosition() - vecSource).MagnitudeSqr() < fRange * fRange)
                    {
                        TestDist = Distance;
                        pResult = pPed;

                        if (pTargetScreenX)
                        {
                            *pTargetScreenX = ScreenCoords.x / (RsGlobal.screenWidth * 0.5f) - 1.0f;
                            *pTargetScreenY = ScreenCoords.y / (RsGlobal.screenHeight * 0.5f) - 1.0f;
                        }
                    }
                }
            }
        }
    }

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    i = VehiclePool.GetSize();

    while (i--)
    {
        pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle && pVehicle != FindPlayerVehicle(-1, false))
        {
            if (CDarkel::ThisVehicleShouldBeKilledForFrenzy(pVehicle) || freeRoaming2PlayerMode)
            {
                if (CSprite::CalcScreenCoors(pVehicle->GetPosition(), &ScreenCoords, &ScaleX, &ScaleY, true, true))
                {
                    Distance = CMaths::Sqrt((ScreenCoords.x - ScreenX) * (ScreenCoords.x - ScreenX) +
                                            (ScreenCoords.y - ScreenY) * (ScreenCoords.y - ScreenY));

                    if (Distance < TestDist && (pVehicle->GetPosition() - vecSource).MagnitudeSqr() < fRange * fRange)
                    {
                        TestDist = Distance;
                        pResult = pVehicle;

                        if (pTargetScreenX)
                        {
                            *pTargetScreenX = ScreenCoords.x / (RsGlobal.screenWidth * 0.5f) - 1.0f;
                            *pTargetScreenY = ScreenCoords.y / (RsGlobal.screenHeight * 0.5f) - 1.0f;
                        }
                    }
                }
            }
        }
    }

    return pResult;
}

CEntity *CWeapon::PickTargetForHeatSeekingMissile(CVector Origin, CVector AimingVector, float Tolerance,
                                                  CEntity *pException, bool bPlanesPriority,
                                                  CEntity *pPreferredExistingTarget)
{
    CEntity *pResult = NULL;
    float BestValSoFar = 99999.9f, TestVal;

    Origin += AimingVector * 5.0f;

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle && pVehicle != pException && pVehicle->m_nVehicleFlags.bVehicleCanBeTargettedByHS &&
            pVehicle->m_nHealth > 0.0f)
        {
            TestVal = EvaluateTargetForHeatSeekingMissile(pVehicle, Origin, AimingVector, Tolerance, bPlanesPriority,
                                                          pPreferredExistingTarget);

            if (TestVal >= 0.0f)
            {
                if (TestVal < BestValSoFar)
                {
                    BestValSoFar = TestVal;
                    pResult = pVehicle;
                }
            }
        }
    }
    return pResult;
}

float CWeapon::EvaluateTargetForHeatSeekingMissile(CEntity *pPotentialTarget, CVector &vOrigin, CVector &vAimingVector,
                                                   float fTolerance, bool bPlanesPriority,
                                                   CEntity *pPreferredExistingTarget)
{
    float Distance = (pPotentialTarget->GetPosition() - vOrigin).Magnitude();
    CVector EndOfTestLine = vOrigin + 250.0f * vAimingVector;
    CVector TestPos = pPotentialTarget->GetPosition();
    float DistanceFromLine = CCollision::DistToLine(&vOrigin, &EndOfTestLine, &TestPos);
    float TestVal = DistanceFromLine / Distance + CMaths::Sqrt(Distance) * 0.1f;

    if (DistanceFromLine * fTolerance < Distance)
    {
        if (bPlanesPriority && pPotentialTarget->GetType() == ENTITY_TYPE_VEHICLE)
        {
            CVehicle *pVehicle = (CVehicle *)pPotentialTarget;
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                TestVal *= 0.25f;
            }
        }

        if (pPreferredExistingTarget && pPreferredExistingTarget == pPotentialTarget)
        {
            TestVal *= 0.25f;
        }
        return TestVal;
    }
    return -1.0f;
}

void CWeapon::DoWeaponEffect(CVector shotOrigin, CVector shotVector)
{
    char fxName[32];
    bool8 createFx = false;
    eWeaponType weaponType = GetWeaponType();

    if (weaponType == WEAPONTYPE_FLAMETHROWER)
    {
        strcpy(fxName, "flamethrower");
        createFx = true;
    }
    else if (weaponType == WEAPONTYPE_SPRAYCAN)
    {
        strcpy(fxName, "spraycan");
        createFx = true;
    }
    else if (weaponType == WEAPONTYPE_EXTINGUISHER)
    {
        strcpy(fxName, "extinguisher");
        createFx = true;
    }

    if (createFx)
    {
        if (m_pWeaponFxSys == NULL)
        {
            RwMatrix *pAimMat = RwMatrixCreate();
            g_fx.CreateMatFromVec(pAimMat, &shotOrigin, &shotVector);
            CVector offset(0.0f, 0.0f, 0.0f);
            m_pWeaponFxSys = g_fxMan.CreateFxSystem(fxName, (RwV3d *)&offset, pAimMat, false);

            if (m_pWeaponFxSys)
            {
                m_pWeaponFxSys->CopyParentMatrix();
                m_pWeaponFxSys->Play();
                m_pWeaponFxSys->SetMustCreatePrts(true);
                m_pWeaponFxSys->SetConstTime(true, 1.0f);
            }
            RwMatrixDestroy(pAimMat);
        }
        else
        {
            RwMatrix *pAimMat = RwMatrixCreate();
            g_fx.CreateMatFromVec(pAimMat, &shotOrigin, &shotVector);
            m_pWeaponFxSys->SetMatrix(pAimMat);
            m_pWeaponFxSys->SetConstTime(true, 1.0f);
            RwMatrixDestroy(pAimMat);
        }
    }
    else
        StopWeaponEffect();
}

void CWeapon::StopWeaponEffect()
{
    if (m_pWeaponFxSys && GetWeaponType() != WEAPONTYPE_MOLOTOV)
    {
        m_pWeaponFxSys->Kill();
        m_pWeaponFxSys = NULL;
    }
}

float CWeapon::TargetWeaponRangeMultiplier(CEntity *pTarget, CEntity *pOwner)
{
    if (pTarget && pOwner)
    {
        if (pTarget->GetIsTypeVehicle())
        {
            CVehicle *pVeh = (CVehicle *)pTarget;
            if (pVeh->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                return 3.0f;
        }
        else if (pTarget->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pTarget;
            if (pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                    return 3.0f;
            }
            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetIsTypeVehicle())
            {
                CVehicle *pVeh = (CVehicle *)pPed->m_pAttachToEntity;
                if (pVeh->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                    return 3.0f;
            }
        }

        if (pOwner->GetIsTypePed() && ((CPed *)pOwner)->IsPlayer())
        {
            // one statement in the original (every instruction is on one line, with no local): the two-player
            // drive-by camera doubles the range, the heli cannon's first-person camera triples it
            return TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING ? 2.0f
                   : TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON        ? 3.0f
                                                                                                        : 1.0f;
        }
    }
    return 1.0f;
}
