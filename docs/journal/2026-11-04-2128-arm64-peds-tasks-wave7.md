# arm64 for Peds, Tasks and Events, wave 7

## Done

Each change checked on both architectures (armv7 `make` and `make ARCH=arm64` identical, every changed function
still matching on armv7).

- **Now link on arm64** (rows dropped from `config/nonmatching-arm64.csv`): `PedIntelligence.o` and
  `TaskSecondary.o`.
- PedIntelligence: every function of its own already matched (the `CDecisionMaker` constructor `funcdiff` lists is
  a COMDAT copy kept from an earlier object, outside the unit's ranges); what differed was the string pool's order.
  `ms_ped_DM_Names`/`ms_grp_DM_Names` are now defined after `CDecisionMakerTypes::LoadEventIndices`, so
  `"PedEvent.txt"` comes first (`docs/symptoms/arm64-string-pool-order-follows-global-definitions.md`).
- TaskSecondary: `CTaskSimpleDuck`'s constructor assigns its flags and `m_vecMoveCommand` in the body (the columns
  of lines 1646-1661 are the `=`'s, and line 1651 is an inlined `CVector2D::operator=`); both `Clone`s then merge
  the stores as the original does (`docs/symptoms/arm64-mem-initializers-change-inlined-store-merging.md`).
- PedFight `SetPedAtomicVisibilityCB` (10/11 on arm64): `pData` is a flag passed as a pointer, tested on its low 32
  bits (`cbz w1`): `if ((RwBool)(uintptr_t)pData == FALSE)`. The spelling of the cast is **unconfirmed** (any
  truncation to a 32-bit integer gives the same code; `(int)pData` doesn't compile for arm64).
- TaskCarUtils `CTaskUtilityLineUpPedWithCar::ProcessPed`: the gravity step reads the ped's height into
  `vecOffset.z` first. Line 2454 has the load of `z` at column 37 (`vecOffset.z = pPed->GetPosition().z;` with two
  tabs; the else branch's identical statement on line 2468 has 38, three tabs), `fGravityZStep` is declared on 2452
  and assigned on 2457, and the test on 2460 has its `+` at column 19 (`if (vecOffset.z + fGravityZStep < ...)`).
  idiff 0.987 to 0.998: what's left is one block's placement (below).

## Learned

- **SimplifyCFG hoists an `fmul` on arm64 only while its user is still an `insertvalue`.** AArch64's
  `isProfitableToHoist` refuses an `fmul` whose one user is an `fadd`/`fsub` when contraction is on (it would rather
  fuse them). At the first SimplifyCFG after inlining, an inlined `operator*` returning a `CVector` (an HFA, returned
  in registers) still builds its result with `insertvalue`s, which InstCombine only folds afterwards, so the hoist is
  allowed there, and only there. Both arms must then start with the same instructions: a member access (a GEP on
  `this`) first in one arm stops it.
- `CPed::KillPedWithCar` (PedFight, the bonnet's `SetMoveSpeed`): the original hoists `0.1f * GetRight()` and the
  load of the ped's `m_vecMoveSpeed.x` above `if (CGeneral::GetRandomNumber() & 1)`. The DWARF puts the hoisted
  `GetMatrix` and `operator*` on line 532 (the else arm: calls keep the first successor's location, and InstCombine
  had already inverted the branch), line 530 holds only an `operator+`. Ours doesn't hoist because the else arm starts
  with `GetMoveSpeed()`'s GEP. Writing `m_vecMoveSpeed` in both arms makes EarlyCSE reuse the address of line 520's
  `m_vecMoveSpeed = vecDelta;` and the hoist happens, but then that address lives across the call to `rand` (`add x27,
  x20, #0x68`, a callee-saved register more, the frame shifts) and armv7 stops matching: not the original's shape.
- Block placement left in two functions: TaskCarUtils `ProcessPed` (the boat-not-upside-down block, `ldr w26, [sp,
  #0x138]; b`, comes after the `MIN` block of line 2486 in the original, before it in ours) and TaskCarUtils
  `IsCarSlowJackRequired` (the original shares the `b = false` return block between the AnimGroup 15/16 path and the
  jump table's default and tail-duplicates the `cset` return into the `CAR_DOOR_RR` case). For the latter, the
  original's line 1144 has the AnimGroup load at column 31 and the range compare at column 75, and line 1146 an
  `if (` at column 6: an `else if (AnimGroup == 15 || AnimGroup == 16) { if (iDoor == CAR_DOOR_LF) ... }` gives the
  same arm64 code as our `switch` but breaks armv7 (130 bytes against 128), so it isn't that either.

## Left

- PedFight `KillPedWithCar` (above), PlayerPed `KeepAreaAroundPlayerClear` (registers only: the loaded `x` and `yz`
  of the vehicle's position swap `s0`/`d1`), TaskCarUtils (two block placements above), TaskCarAccessories
  `CTaskComplexGoToCarDoorAndStandStill::ControlSubTask` (the original keeps two copies of `m_vTarget = vNewTarget;
  CreateSubTask(STAND_STILL)`, lines 423 and 467, where ours merges them; its `bFoundValidDoor` path stores
  `m_vTarget.z` before `x`/`y` through `add x22, x20, #0x48`), TaskJumpFall `CTaskSimpleLand::ProcessPed` (the
  original's `return true` after the move-anim loop jumps to a shared return block that ours duplicates, and its
  `BlendAnimation` block falls through where ours puts it out of line; line 1387's first `&&` operand has column 19),
  and the units not started this wave: EventHandler, Ped, PedGeometryAnalyser, TaskGangs, TaskGoTo.
