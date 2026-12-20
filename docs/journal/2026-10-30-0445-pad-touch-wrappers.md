# 2026-10-30: Pad's touch-query wrappers (#127)

## Done

- `wip/Code/Core/Pad.cpp` went from 90 to 111 of 121 matching functions. Fixed: JumpJustDown, SprintJustDown,
  GetGroupControlBack, IsPinchZooming with SniperZoomIn/Out, DisableHorn with GetHorn/HornJustDown,
  GetLookBehindForCar, WeaponJustDown, DuckJustDown, ShiftTargetLeft/RightJustDown, GetAutoClimb,
  WillBulletHitSomething, GetRightAnalogue, LookAroundLeftRight, GetCarGunLeftRight, ProcessStoppie,
  GetSteeringUpDown. `make` is identical; the unit stays in `wip/` (its first comment lists the ten left).
- No FAKEMATCH: every fix follows the line table's columns or the DWARF (locals, lexical blocks, inlined calls).

## Learned

- The line table's columns told the shape of nearly every wrapper: several tests on one line with `||`/`&&`
  columns means one condition (JumpJustDown's `DisablePlayerControls || bDisablePlayerJump ||
  CRopes::IsPlayerControllingACrane()`), and the operator's column gives the operand order
  (`!DisablePlayerControls && pPlayer` in ShiftTarget*JustDown; `else if` shifts a call's column by 5 in
  WeaponJustDown's `if (n == 1 && IsTouched(...)) ... else if (n == 2 && IsReleased(...))`).
- The DWARF's lexical blocks gave `if (CWidgetRegionLook *pWidgetRegionLook = ...)` (IsPinchZooming) and
  `if (CVehicle *pPlayerVehicle = ...)` (DisableHorn); an inlined call listed in the DWARF found code the draft had
  written out by hand (GetLookBehindForPed in LookAroundLeftRight, GetType in GetRightAnalogue: the original
  compares the entity's type field with 0, not its status).
- Return values of touch queries kept as bools: `if (IsTouched(...)) return true;` gives the original's
  `movs r5, #0 ... movne r5, #1`, `return IsTouched(...)` passes the call's result through.
- Locals' declaration order sets their stack slots: `pHitEntity` before `colPoint` (their DWARF lines) in
  WillBulletHitSomething.
- `make` doesn't recompile `wip/` drafts: run `make compile` before counting from `build/cc/wip/`.
- New symptoms in `docs/symptoms/`: early returns sharing the exit, the declaration in an `if` keeping the returned
  bool's zero-extension, no `else` before a re-test, a product with a ternary in one expression.

## Next

- GetSteeringLeftRight: rewrite it with the DWARF's locals (nAccelerometerModifier, FinalVal, the flick block's
  `CWidgetRegionFlick *pWidget`) and lexical blocks; its analog part now has GetSteeringUpDown's matching shape.
- GetCarGunUpDown: try GetCarGunLeftRight's tail; then GetCarGunFired, GetEnterTargeting, GetWeapon,
  GetFreeAimAssistance, GetHandBrake, ProcessWheelie and Update.
