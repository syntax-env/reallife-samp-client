# 2026-10-31: Weapon.cpp near-misses (#196, 36 → 41) and carctrl shapes from the DWARF (#83)

**Done**
- `wip/Code/Weapons/Weapon.cpp` (#196): five near-misses match, four of them logic slips the DWARF and line table
  showed:
  - `DoDriveByAutoAiming`: the DWARF's `radius` (line 3109, the inlined `operator-`/`Magnitude` are on its line)
    holds the shot length passed to both `FindObjectsInRange` calls; `ShotLength` is only assigned at the end.
  - `FindNearestTargetEntityWithScreenCoors`: `TestDist = Distance; pResult = ...;` come before the
    `if (pTargetScreenX)` block (line 0, merged; the `if` is at the body's indentation, lines 4205-4208).
  - `DoTankDoomAiming`: the vertical distance adds `GetMatrix().tz + ShotGoingUpPerMeter * HorizontalDist` (the
    product written second); see the new symptom file.
  - `Update`: the reload branch was one `if` too deep. The original tests `if (pReloadAnim)` / `else if
    (bForceUseAnim)` / `else` (timer path) after the anim lookup's `if`, with `pReloadAnim = NULL` (line 3318 is at
    the lookup's indentation), so a missing anim falls back to the timer path; `GetCrouchReloadAnim` tests
    `WEAPONINFO_CROUCHFIRE` before `WEAPONINFO_RELOAD` (`src/Code/Weapons/WeaponInfo.h`, its only user).
  - `DoWeaponEffect`: the "already have an effect" branch also calls `SetConstTime(true, 1.0f)`.
- `DoDriveByShootings`: `nAnimGroup`/`bCanShootFwd`/`bFireWeapon` initialised as their location lists say (const 0
  first), the anim ids as an if / else-if (`bLowVehicle`) / else chain, `bFireWeapon` set true per branch. Same bytes.
- `wip/Code/Control/carctrl.cpp` (#83): no function changed matching (131/138). `FindMaxSteerAngle` got the DWARF's
  locals (`MaxForSpeed`, `BaseVal`, a `MIN` macro); `TestCollisionBetween2MovingRects` the line table's
  `MaxValN = MinValN; MaxValN -= ...;` shape. Both give the same bytes.

**Learned**
- New symptoms: `docs/symptoms/line-zero-call-after-a-branch-is-the-other-branchs-too.md` (DoWeaponEffect) and
  `docs/symptoms/multiply-in-a-later-block-is-the-second-operand.md` (DoTankDoomAiming).
- This part of `Weapon.cpp` writes `if(` without a space in places (`DoDriveByShootings`: `if(` conditions start at
  tabs+4); calibrate columns per function.
- `CreateConvoy`'s `cmp #0; beq`: the original's location lists have no entry starting between the compare and the
  branch, so the blocking `DBG_VALUE` (if that's what it is) restates a location already live. Still unsolved.
- `SteerAICarWithPhysicsFollowPath_Racing`: both versions load the five fields before storing them; only the order
  differs (ours L5 L3 L4 L1 L2 / stores reversed, the original's in source order). `tools/storeruns.py` flags the
  original's run as not following the unchaining rule.
- `DoDriveByShootings`: the final IR has three `RpAnimBlendClumpGetAssociation` calls in both, so the original's
  separate third call is a codegen (tail merge / register allocation) difference.

**Next**
- #196: draft `Fire`, `FireInstantHit`, `DoBulletImpact`, `FireInstantHitFromCar` and the static initialiser; then
  FireProjectile's reload and DoDriveByShootings's third branch.
- #83: the three near-misses as in the draft's first comment.
