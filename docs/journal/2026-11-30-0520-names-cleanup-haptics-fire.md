# 2026-11-30: #2815 cleanup: the haptic effects and the flame fires' burn time in Core's headers

**Done** (the cross-directory part of #2815, constants kept local or defined twice while each directory agent
could only edit its own headers):

- `Code/Core/Haptics.h` now has the `HAPTIC_EFFECT_*` indices `CHaptics::PlayEffect` and `StartContinuousEffect`
  take: Weapon.cpp's ten, Explosion.cpp's one and TaskAttack.cpp's three moved there, plus seven new ones for the
  numbers Events.cpp (the player's pain), Automobile.cpp (a door swinging shut, a hard and a soft collision),
  Vehicle.cpp (the vehicles' guns, which play the pistol's 86, and their rockets) and `CWeapon::FireFromCar` passed
  bare. All ours (the DWARF has no names for them).
- `FLAME_FIRE_TIME_MS` (7000), defined in both BulletInfo.cpp and ShotInfo.cpp, is in `Code/Core/Fire.h` next to
  `MAX_FIRES`. The other fires started with 7000 (World, Fire, the vehicles' blow-ups) pass it straight to
  `StartFire`'s `ArgBurnTime` and stay numbers.

**Learned:** the `CPad::StartShake_Distance` pairs (Explosion's 300/128, Weapon's 240/128) are each used by one
unit only; the other shakes go through `StartShake` with other pairs, so they stay local.

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects shows no
"only in ours"; `tools/format.sh --check` clean.
