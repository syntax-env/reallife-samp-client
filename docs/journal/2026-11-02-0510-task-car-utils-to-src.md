# TaskCarUtils (#171): builds from src/, two same-size functions in nonmatching.csv

## Done

- `CCarEnterExit::GetPositionToOpenCarDoor` is now the original's size (904 -> 908 bytes). Its iOffsetType part
  and line 951's monster/big test have the original's structure. Two register differences are left: the result
  pointer and pModelInfo swap r4/r5, and the bike branch's sums swap s2/s4.
- Both non-matching functions (`GetPositionToOpenCarDoor`, `CTaskUtilityLineUpPedWithCar::ProcessPed`) are the same
  size, so `Code/Task/TaskCarUtils.cpp` moved to `src/` with two rows in `config/nonmatching.csv` (the object's first
  rows). `make` is identical. The chunk's other unit, `TaskCounter.cpp`, was already in `src/`, so #171 closes.
- The wip header's notes are now comments above the two functions. The notes on matched functions are in the earlier
  journal entries.

## Learned

- **Why the original's front-door test stays a branch.** Pass 2 found that `-phi-node-folding-threshold=1`
  reproduces it. In ours, the module-level SimplifyCFG runs `FoldBranchToCommonDest` on the rear-test block's
  (now unconditional) branch. That CSEs the block's leading `or iDoor, 2` with the front test's identical `or`
  (`checkCSEInPredecessor`), so the block costs 2 (icmp + select) and `FoldTwoEntryPHINode` folds it. The CSE gives
  up at the first instruction it can't remove, a `dbg.value` included. iOffsetType's location list in the original
  starts with `DW_OP_consts 2` just after the 898 select's `movs r2, #2`, so the original assigned 2 before the rear
  test. `else { iOffsetType = 2; if (rear) iOffsetType = 1; }` gives that `dbg.value`, the block costs 3, and the
  structure (and the location list) come out as the original's (`docs/symptoms/dbg-value-at-block-head-keeps-an-if-a-branch.md`).
  898's `||` column (34) fits `else if (` at the front test's depth, not the nested `if`, so the exact form is still
  unknown.
- **Line 951's test** starts with the `||` (the monster truck compare is at column 3: `if (... == MONSTERTRUCK` on
  950, `|| (...)` on 951), and its columns (pHandling 15, mFlags 26, `&` 33) put the flag test before the plane
  test. Written that way, the flag test stays a word load and `andsne` under `ittt ne`, as in the original. With the
  type test first it was `ldrb` + `lsls` + `bpl` (`docs/symptoms/flag-test-first-keeps-a-word-load-and-ands.md`; the
  mechanism is unconfirmed).
- Line 883's 101/rear test written AnimGroup first, with `bRearDoor` never assigned (`bool bRearDoor = false;`,
  DW_AT_const_value 0), gives the original's code. The AnimGroup load's column (39) would fit a `bRearDoor && `
  prefix, and the orr's (75) is the rear test's `||`. No text found fits both.

## Next

- `GetPositionToOpenCarDoor`: the r4/r5 swap (the sret pointer and pModelInfo). Greedy's queue order decides it, from
  live-interval sizes on the pre-placement block order, so the source order of blocks (the bike branch, the switch
  cases, the return) is the lever. `-debug-only=regalloc` on `tools/cc-debug.sh` shows the order. The s2/s4 swaps in
  the bike branch's two vector sums may follow from it.
- `ProcessPed`: as before (three register/scheduling spots, `config/nonmatching.csv`).
- After merge: `tools/nonmatching.py --create` opens `Nonmatching: Code/Task/TaskCarUtils.cpp`.
