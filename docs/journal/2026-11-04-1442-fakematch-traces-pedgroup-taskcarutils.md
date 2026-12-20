# FAKEMATCH cleanup by compiler traces: PedGroup, TaskCarUtils

Session: Claude Code, compiler-trace round (#1422, #1285, #1268).

## Done

- **#1422** (`CGroupEventHandler::ComputeResponseLeaderExitedCar`): the `switch` with the dead `if (pVeh)` is gone.
  The function is now `if (X == FirstWaitingAnimGroup() || X == SecondWaitingAnimGroup()) {...} else {...}`, with
  two invented inline helpers returning `Int8`. It matches armv7 and arm64, the DWARF compares clean, and it
  reproduces the original's rows: the `ldrb` at the start of `X`, and `subs`/`cmp`/`bhi` all at the `||`, which a
  `switch` couldn't give. It is still a FAKEMATCH (the helpers' names and type are guesses), but closer to the
  evidence. Count unchanged (45).
- **#1285** (`CCarEnterExit::GetNearestCarPassengerDoor`): traced, no source change. The FAKEMATCH comment now
  names the pass and the property.
- **#1268** (`ms_groups`' `.bss` order): traced in clang's CodeGenModule, no source change. The comment now states
  the ordering rule.

## Learned

- **Range tests on bytes:** the first InstCombine (in the module pipeline, after DeadArgElim and before the inliner)
  narrows `icmp eq (zext i8 X), C` (`foldICmpWithCastAndCast`). The SimplifyCFG right after it builds the switch and
  then the range on i8, which leaves a `uxtb` on armv7. The first SimplifyCFG (before SROA) can't merge an `||`,
  because clang loads `X` twice. A right-hand side that becomes a constant only after inlining keeps the chain on
  i32, but only if it is a narrow-typed call (`sext`), so it isn't swapped. A `static` helper doesn't work: IPSCCP
  folds its return value before InstCombine. Symptom file:
  `docs/symptoms/byte-range-test-uxtb-from-early-narrowing.md`.
- The same pattern is in `GetNearestCarPassengerDoor`'s own `switch (AnimGroup) case 15/16` (TaskCarUtils.cpp:74 in
  the original: the `ldrb` at 74:23, the range at 74:67). There the first compare's right side is about 11
  characters, against 29 in PedGroup's. Not changed here.
  **Corrected (2026-11-05, #2053):** the text before the `||` isn't only a right side. Here it's ` + ANIM_VEH_STD`,
  in PedGroup ` + ANIM_VEH_STD == ANIM_VEH_COACH`.
- **#1285:** InstCombine's `SliceUpIllegalIntegerPHI` narrows the join's i8 `bFreeDoor` phi. It puts an
  `icmp ne i8 bFreeDoor.0, 0` at the end of each incoming block. With the FAKEMATCH, the incoming blocks are three
  else blocks, kept alive by their stores until the inliner. With the `&&` chain, the first SimplifyCFG removes the
  empty end block, so the extracts land in the test blocks (1092). With one shared else, `bFreeDoor.0` has a single
  use and is narrowed to i1 itself, so there is no normalisation (1012). The original brought `bFreeDoor.0` in
  through two or more separate non-empty blocks, which the backend tail-merged.
- **#1268:** the `.bss` order is the module's global list order. `GetOrCreateLLVMGlobal` appends a global at its
  first reference or definition, and appends it again at its definition if the initializer's type differs.
  Deferred bodies are emitted only in `Release()`.

## Next

- #1422: if a header turns out to have a narrow-typed constant getter for vehicle anim groups, use it.
  **Corrected (2026-11-05, #2053):** there's no getter. The sites add `ANIM_VEH_STD` and compare with
  `ANIM_VEH_COACH`/`ANIM_VEH_BUS`; the "constant only after inlining" reading was wrong. See
  `docs/journal/2026-11-05-0302-anim-group-compare-is-an-add.md`.
- #1285: find a natural source that gives each failing test of the chain its own non-empty block until the inliner.
