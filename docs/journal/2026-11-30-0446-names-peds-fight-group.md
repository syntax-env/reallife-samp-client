# 2026-11-30: names for the constants in PedFight, Ped, PedGroup and PedIntelligence (#2815)

## Done

- `PedFight.cpp`: the original's names where its DWARF has them: `DoesLOSBulletHitPed` returns `eBulletHitType`'s
  `PED_BODY_HIT`/`PED_HEAD_HIT`/`PED_MISS_HIT`, and `KillPedWithCar` tests `MF_IS_BIG` (`VehModelFlags`); both
  enums move from "only in the original" to "the same" in `tools/cuenums.py`. Ours: `KillPedWithCar`'s four
  `nUDLR` directions (`CAR_HIT_UP`/`DOWN`/`LEFT`/`RIGHT`).
- `Ped.cpp` (8), `PedGroup.cpp` (4) and `PedIntelligence.cpp` (2), names ours: the rich ped's chance and money,
  the interior height, the fade steps, the wetness thresholds, the bleeding draw distance; the group's stare time
  and response distances and the placement's hit-object count; the attractor scan's entity count and the
  dead-ped-walking damage interval. `PedIntelligence.cpp`'s FAKEMATCH functions (`TestPedStuck`,
  `ScanForCollisionEvents`) are untouched.
- Both builds identical; `cuenums --brief` gains no "only in ours" in any of the four units.

## Next

- `Ped.cpp`'s `loop < 13` weapon-slot loop can use `PED_NUM_WEAPON_SLOTS` once #2841 merges.
- `PedAttractor.cpp` and the rest of `Code/Peds`.
