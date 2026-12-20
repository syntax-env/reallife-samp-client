# 2026-11-01: Physical.cpp pass 5: ApplySpeed, ProcessCollision, PositionAttachedEntity and the SimpleCar list match (chunk #128)

**Done:** `wip/Code/Core/Physical.cpp` from 56/67 (#1061) to 60/67. Two more functions reach the original's size.

- `ApplySpeed` (2052 -> 2068, matches): the columns of the pool-table tests put a 21-character token after the `*`
  (the compare at 89, the `&&` at 91): `m_vecMoveSpeed.x * CTimer::GetTimeStep()`, not the local `fTimeStep`. With
  the getter in each test the first `&&` folds position-first as in the original
  (`docs/symptoms/getter-read-per-test-instead-of-a-local-copy.md`). The door's crossing test is `>=` (columns 18-19
  of line 793, the original's `blt`), the gravity case zeroes the speeds in two assignments (a NEON memset).
  `ProcessCollision` matches with it (its tail call's offset).
- `PositionAttachedEntity` (2648 -> 2700, matches): logic slips. The detach rules are per model: for the dumper
  (406) `m_nSuspensionHydraulics != 0 && != old` or a damage impulse `> 0` from a building, for the forklift (530)
  `== 0 && old != 0` or an impulse `> 0.1 * m_fMass`; they set `bForceDetach` (const 0 in the DWARF: the phi's value
  is lost), tested first in the parent-damage `if` (`if (bForceDetach || ...)`, its `||` at 5836:4). No `goto`. The
  tilt matrix is `ResetOrientation()` + `Rotate(m_vecAttachTiltOffset)` (the DWARF's inlined `CMatrix::Rotate`), not
  `SetRotate`; the 363 path calls `SetUsesCollision(true)` after detaching (5871); the attach position goes through a
  second `vecFinalPosition` (5789) stored per component; the hanging block subtracts `m_vecMoveSpeed` itself (its
  loads carry `operator-`'s lines; `vecOrigVel` has no location) and applies the other force at
  `vecPos + GetPosition() - ...`.
- `ProcessCollisionSectorList_SimpleCar` (1236 -> 1204, matches): `else if` after the lamp-post test (5226:21 is
  `else if (pEntity != this`), `SetHasContacted(true)` before the friction restores (the restores are tail-merged
  between the two cases), and `pPhysical` declared before `if (nNoOfCollisions > 0)` as its DWARF block says: that
  alone turned `cmp #1; bge` into the original's `cmp #0; bgt`
  (`docs/symptoms/local-declared-before-an-if-flips-the-compare.md`). `bDone` is set by each applied collision (its
  location list; the line between each `ApplyCollision` and the next statement); no code.
- `ApplyCollision(CPhysical*)` (7100 -> 7148, ratio 0.77 -> 0.999): the ped/ped case's ReportCollision calls are
  inside the `!bInfiniteMass && !bCoorsFrozenByScript` blocks (the original's outer test skips the report; that is
  also why it keeps 0x2004 and ApplyMoveForce's 0x60 apart), the attached test is
  `(pPhysical->m_pAttachToEntity && !...bHangingPhysics)` (column 17 then the `&&` at 35), and every force is
  `(Va2 - Va) * Ma` / `-(Vb2 - Vb) * Mb` (columns 30/36 and 31/37 in all eight places of both functions).
- `ApplySoftCollision(CPhysical*)` (5544 -> 5496, ratio 0.58 -> 0.998): the bPhysicalMovingInfiniteMass block also
  clears `bThisStandingOnPhysical` (the original's `and r0, r0, r9` at line 3010 is that flag's merge), so its uses
  are plain `bThisStandingOnPhysical`.
- Left in both: three `vmul`s of `vecForceB` with the operands the other way round; Reassociate's ranks decide it
  (`docs/symptoms/float-multiply-operands-ordered-by-reassociate.md`), not found which shape the original had.

**Learned:** counting the instructions per call target (`anno.py` on both, `uniq -c`) and following which block an
`&&`'s failure goes to found most of today's slips; `CTimer::GetTimeStep()` written in place of a local is visible
in the columns as 12 extra characters.

**Next:** `ProcessCollisionSectorList` (+116, ratio 0.28: the original keeps `this` in a stack slot and hoists other
constants; check its cases the same way), the `vecForceB` vmul order, `AttachEntityToEntity`'s -2 bytes; then the
unit can go to `src/` with same-size stragglers in `config/nonmatching.csv`.
