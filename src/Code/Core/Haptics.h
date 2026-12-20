#pragma once

// The effect indices CHaptics::PlayEffect and StartContinuousEffect take, named after where they're played
// names ours, not the original's (unconfirmed)
#define HAPTIC_EFFECT_VEHICLE_GUN 3  // CWeapon::FireFromCar, from the player's vehicle
#define HAPTIC_EFFECT_SMG 4
#define HAPTIC_EFFECT_PUNCH 6  // an unarmed hit
#define HAPTIC_EFFECT_MELEE_WEAPON_HIT 9  // a hit with another melee weapon
#define HAPTIC_EFFECT_CAR_DOOR_SLAM 14  // a door or panel of the player's car swinging shut
#define HAPTIC_EFFECT_ASSAULT_RIFLE 22
#define HAPTIC_EFFECT_ROCKETLAUNCHER 43
#define HAPTIC_EFFECT_VEHICLE_ROCKET 44  // a vehicle's rocket or missile
#define HAPTIC_EFFECT_SHOTGUN 77
#define HAPTIC_EFFECT_EXPLOSION 81
#define HAPTIC_EFFECT_PISTOL 86  // also the vehicles' guns (CVehicle::GetPlaneWeaponFiringStatus and the like)
#define HAPTIC_EFFECT_MP5 87
#define HAPTIC_EFFECT_RIFLE 88
#define HAPTIC_EFFECT_CAR_HARD_HIT 94  // CAutomobile::dmgDrawCarCollidingParticles, above its impulse threshold
#define HAPTIC_EFFECT_CAR_SOFT_HIT 97  // and below it
#define HAPTIC_EFFECT_PLAYER_PAIN 101  // the player taking damage
#define HAPTIC_EFFECT_FLAMETHROWER 111
#define HAPTIC_EFFECT_CHAINSAW 116  // the player's running chainsaw
#define HAPTIC_EFFECT_MINIGUN 121
#define HAPTIC_EFFECT_FIXED_MACHINE_GUNS 666  // CVehicle::FireFixedMachineGuns

#if defined(__aarch64__) || defined(__x86_64__)

// The arm64 build has no haptics: the arm64 original has no TouchSense symbol and no CHaptics in its DWARF, and its
// callers keep only what their arguments do (CPedDamageResponseCalculator::ComputeWillKillPed still calls
// FindPlayerPed for the test around CHaptics::PlayEffect, then drops it).
class CHaptics
{
public:
    static void SetLevel(int level) {}
    static void PlayEffect(int level, int effectIndex) {}
    static void StopContinuousEffect() {}
    static void StartContinuousEffect(int level, int effectIndex) {}
};

#else

#include "../../OSWrapper/OS_AND/BUILD/jnilibs/immersion/TouchSenseImm.h"

class CHaptics
{
public:
    static void SetLevel(int level) { TouchSense::instance()->setHapticsLevel(level); }
    // The level is the first argument: CExplosion::AddExplosion's copy passes 1 where the others pass 2, all with 20
    // last.
    static void PlayEffect(int level, int effectIndex)
    {
        TouchSense::instance()->playBuiltinEffect(level, effectIndex, 115, 20);
    }
    static void StopContinuousEffect() { TouchSense::instance()->stopContinuousEffect(); }
    static void StartContinuousEffect(int level, int effectIndex)
    {
        TouchSense::instance()->startContinuousBuiltinEffect(level, effectIndex, 115, 20);
    }
};

#endif
