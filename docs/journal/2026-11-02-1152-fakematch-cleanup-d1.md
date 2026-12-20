# 2026-11-02: FAKEMATCH cleanup batch D1 (TaskBasic, TaskCarUtils): no FAKEMATCH removed, door tests decoded

## Done

- `CCarEnterExit::GetNearestCarPassengerDoor` (`TaskCarUtils.cpp`, #1285): the `case 15/16` door and four of the
  five door blocks are now one `&&` chain each, a bracketed `!a || b` group per line, instead of nested `if`s (same
  bytes with both compilers). The fifth door, the FAKEMATCH, stays; its comment says what the line table shows.
- `CTaskSimpleIKChain::Clone`, `CTaskSimpleIKLookAt::Clone`, `CTaskSimpleIKPointArm::Clone` (`TaskBasic.cpp`): the
  clone's local is `pTask`, as the DWARF has it (was `pClone`).
- #1000, #1008, #1021 and #1277 investigated and released with notes; #1153 not started.

## Learned

- **A group's last branch takes the `&&` that encloses it** (`docs/symptoms/group-last-branch-at-the-enclosing-and-column.md`).
  In `if ((A1 || A2) && (B1 || B2))` clang emits the left side of the `&&` under the `&&`'s location, so `A2`'s
  branch, which has no location of its own, sits at the `&&`'s column; the last group's sits at the condition's
  start. The original's door lines (95:68, 97:71 and the same on 109/111, 125/127, 149/151, 166/168, 78) have their
  last branch past their text, at the line-ending `&&`. Lines 80, 99, 113, 129, 153, 170 (the third group) do too
  (88/89), so each chain has something after the third group on that line that leaves no code. Not found:
  `&& (bFreeDoor = true)` (1092 bytes for the FAKEMATCH door), `(...) == true` on the chain or each group (996/1124),
  `!(chain)` with the 999 stores in the `then` (1012). Value-context `&&`/`||` (`(...) == true`) doesn't move the
  last branch: it stays at the condition's start.
- Columns in `TaskCarUtils.cpp` fit `if(` without a space at one tab (93:5, 142:5) but the door groups need the `(`
  of a bracketed group before the `!` (95: `!` at 7 with two tabs). Assignments on 82 and 101 have no spaces around
  `=` (`vDoorPositionBackLeft=GetPositionToOpenCarDoor(...)`: store at 27, call at 28), 83 has them. The original's
  line 74 isn't a `switch` (the range test is at column 67, not the keyword's), and `AnimGroup`'s load is at the
  start of `vehicle.pHandling->AnimGroup` (column 23), as ours shows for a switch's condition.
- #1021: an inlined callee's unused parameter gets no DIE whether the caller passes NULL or a literal (checked on
  ours: `CTaskSimpleIKLookAt::Clone` passes NULL, `CTaskSimpleIKChain::Clone` the literal, neither has `idString`), and
  a dead literal leaves nothing in `.rodata`. The split piece's `.rodata.str1.1` also lacks strings ours keeps (`""`,
  the `HitFrom...` names: merged by ld into other objects' strings), so it says nothing either way. The original defines the
  same data objects as ours, so no other global (a constant-folded dynamic initialiser) took the number. No
  evidence places the literal.
- #1000: the original's `cmp r4, #0` at 6368:5 is the condition's start, which is also `p`'s column if `p` comes
  first: everything on that line is at the start column. FoldBranchToCommonDest needs the second block's condition
  to cost at most one bonus instruction; with `m_iProgress2` second it costs a GEP and a load (an earlier GEP of the
  same field, CSE'd, would leave only the load). Nothing in the function computes that address earlier.
- #1008: line 2849 is at four tabs with `if (` (9 = 4 + 5; its operands at 39/58 fit `!bShouldLoadSunbatheAnims &&
  !m_pBeachAnimBlock->m_loaded`) but its test is reached on the `bShouldLoadSunbatheAnims == false` path, so it can't
  be inside the `m_bStartStanding && bShouldLoadSunbatheAnims` block: it is after it, mis-indented, or in an `else`.
- #1277: nothing in the line table places the four flags' stores (any non-entry block gives the same bytes).

## Next

- #1285: what follows the third group on lines 80/99/113/129/153/170 (column 88/89) and leaves no code; then whether
  the FAKEMATCH door is a chain like the others with that tail.
- #1153 (ScanToGrabSectorList) is untouched.
