# 2026-11-29: DWARF: TaskCollisionResponse and TaskCarAccessories as the original's

**Done:** `TaskCollisionResponse.cpp` (and the `Serialize` bodies in `TaskCollisionResponse.h`) and
`TaskCarAccessories.cpp` now declare the original's locals, blocks and inlined calls. `dwcmp --types --scopes
--loclists`: TaskCollisionResponse 64 -> 4, TaskCarAccessories 37 -> 7; `--inlined` 62 -> 14 and 24 -> 4. No byte
changed on either build.

**Learned:**

- Most of what was left was in the shape of the code: a `CreateNextSubTask` or `CreateSubTask` that stores into
  `pNextSubTask`/`pSubTask` and returns once, instead of returning from each case. Others were a local the original
  names (`p`, `vecMoveDirn`, `normals`, `dists`, `side`), an `else` that opens the block the DWARF lists, or `int i;`
  declared before its `for`.
- The original's entity-type dispatch in the `Serialize` bodies is an `if` chain of `GetIsTypePed`/`Vehicle`/`Object`
  (only `GetIsTypePed`'s record survives, since the later loads are CSE'd). WalkRoundCar's and BuildingAttempt's
  return early on a wrong type, as #1633's did.
- The `const float min_dot = 0.0f;` locals with no location, at function scope, are `static const` (as #1633's
  `minSpeed`).
- `ComputeEvasiveStepMoveDir`'s cases are in the order 1, 2, 3, 0 (line table against the jump table), and the two
  negated cases use `*= -1.0f`, which the tail merge shares.
- Rows: counted per instruction (column, line-0 rows and line changes against the original's, `lines.py --cols`),
  over every function the sweep flagged. Without columns, no function got worse. With columns, a few changed
  functions did, by a few instructions, where the statements were rewritten (the original's columns are
  tab-indented, and ours follow clang-format).

**Left:** location-list differences with no plain source to explain them: `CTaskSimpleKillPedWithCar::ProcessPed`'s
`iPedPushDir`/`eHitType` and its third `operator+=` (merged away in the original), `pVehicle` in
`CTaskComplexDiveFromAttachedEntityAndGetUp::CreateFirstSubTask`, and `fHeight`, `fPushForce`, `fDetachTime`,
`iSeat`/`bAddedToCar` and `d` in TaskCarAccessories. `CTaskSimpleCarCloseDoorFromOutside::StartAnim` reads the pad
without the inlined `GetPedType`/`IsDisabled` that ours has (the original's source is unconfirmed). The
`CTaskSimpleHitWall`/`CTaskSimpleHitFromBehind` `Serialize` copies dwcmp lists under TaskCollisionResponse are
COMDAT copies from TaskAnims.h.
