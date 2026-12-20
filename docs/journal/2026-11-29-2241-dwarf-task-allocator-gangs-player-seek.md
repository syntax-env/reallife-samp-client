# 2026-11-29: DWARF of formation, taskallocator, TaskGangs, TaskPlayer and TaskSeekEntity

**Done:** locals, scopes, statics and inlined calls in five `Code/Task` units made to agree with the original's
DWARF (`tools/dwcmp.py --types --scopes --loclists`), bytes unchanged on armv7 and arm64:

- `formation.cpp` (15 to 1): the DWARF's names (`i`, `Num`, `ReadPos`/`WritePos`, `PointToBeMergedIn`/`TestPoint`/
  `bFoundPoint`, `NumAttackersAllowedForThisTarget`, `Closest*`, `Points`, `Coors`/`Temp`), function-scope `pVeh`/
  `pObj` in `FindCoverPoints` with `GetColModel` repeated instead of a bound reference, `vOffset` declared at the top
  of `GenerateGatherDestinations` and assigned per member, `MAX`/`ABS` macros and `0.75f * Temp` /
  `vec * f` operand orders from the inlined `operator*` records.
- `taskallocator.cpp` (9 to 1): `updatePause` and `bDoAnyWay` are function-scope `static`s (no location, listed
  first, function scope: `docs/symptoms/static-local-listed-first-in-the-dwarf.md`), loop counters declared before
  their `for`, `TaskIsFighting(Int32)`.
- `TaskPlayer.cpp` (11 to 10): `FORCE_CROUCH_RELOAD_ANIMS`, `TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED` and
  `SWIM_AI_PED_MOVESPEED_MULT` are `static` tweak values.
- `TaskGangs.cpp` (9 to 7): `CTaskComplexProstituteSolicit::CreateFirstSubTask` returns early when the task isn't
  valid (the player locals are at function scope, lines 4838-4852), and `ControlSubTask`'s nearby-ped loop
  `continue`s past the peds it skips (one block holds `pNearbyPed`, `vDiff` and `fDistSqr`).
- `TaskSeekEntity.cpp` (15 to 13): `CTaskComplexSeekEntityAiming::ControlSubTask` with `vDiff.FromSubtract`, `f2`,
  `pTask` and a `pTaskUseGun` cast in each branch that uses it.

**Learned:** `CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>`'s methods in TaskSeekEntity and TaskGangs
are COMDAT copies the link discards (the kept copies come from another unit), so their dwcmp notes there aren't
these units' to fix.

**Next:** the location-list notes left in TaskPlayer (flags set by `if`, initial constants) need the statements'
shapes from the columns; `CTaskComplexSeekEntityAiming::Serialize` tests `GetIsTypePed()` in the original, which is
a shared-header change.
