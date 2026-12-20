# 2026-11-06: TaskAttack.cpp's closing pass (#1633)

**Done** (on top of #2370): the read of the rest of the unit (KillPedOnFootArmed's tail, the gang drive-by,
DestroyCar/Armed/Melee, KillAllThreats, KillPedGroupOnFoot, the stealth kill). `tools/dwcmp.py -a --types --inlined
--scopes` flags 7 functions, down from 28 (19 after #2371's TaskSeekEntity.h changes), and each one left is a
location-list hint or TaskSeekEntity.h's documented `TSeekEntityLate` typedef. cuenums is unchanged: 60/61 enums,
and the one left is the file-local `HIT_*` enum, which nothing uses. Bytes are unchanged on armv7 and arm64.

**Learned**
- **Most "line-offset artefacts" in inlined callees were real.** Mapping each inlined `CreateSubTask` DIE to its
  code address (ours from `llvm-dwarfdump --show-children`, the original's from `tools/locals.py`) showed which call
  line in the original belongs to which of our calls. The differences were the callee's case order, `if
  (!bStayInSamePlace) SEEK else PAUSE` arms written the other way round, and a `CreateSubTask(TASK_FINISHED)` the
  draft had spelt out by hand. Reordering them changed no byte.
- **A spelt-out call can't always be put back.** Restoring that `CreateSubTask(TASK_FINISHED, pPed)` stopped every
  call from being inlined: SimplifyCFG sank them into one call before the inliner ran. Passing `NULL` for the unused
  ped (two differing operands) keeps them apart (`docs/symptoms/sunk-calls-kept-apart-by-a-null-argument.md`).
- **Columns name the variable.** In SetMoveAnim, each `BlendAnimation` call starts at the same column, which leaves
  room for an 8-character assignment target. That's `pAnimFwd = ...`, and its location list has the extra `r0`
  range. KillPedOnFoot::CreateFirstSubTask's line 5380 has the call at column 36, with `=` at 34 and the second
  argument at 102. That fits `|| (m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(...)) != true`
  inside one long condition. With it, the extra `pTargetVehicle` local and its block are gone.
- **A local with no location can still hold a live value**
  (`docs/symptoms/live-values-with-no-location-are-threaded-phis.md`).
- **The Serialize "macros" return early.** The original's line table puts UseGun's, GunControl's and
  KillPedOnFoot's saves at function depth, so the type check returns early instead of wrapping the body. With that
  change, `slot`'s scope and the entity-type `if` chain (`GetIsTypePed`/`Vehicle`/`Object`, as in #2371) match.
- `static const float minSpeed = 0.15f;` is what the original's location-less, value-less `minSpeed` before the
  parameters was. dwcmp's `fnscope-noloc` lists that kind of local, and a plain `const` local would carry a value.

**Next:** nothing for #1633. What's left is location-list hints, in the CVector `SaveDataToWorkBuffer` copies, the
inlined `CreateSubTask` in KillPedOnFoot::CreateNextSubTask and `GetAnimFireTime`'s `bSet2`. The other leftover is
TaskSeekEntity.h's `TSeekEntityLate` typedef, which that header explains.
