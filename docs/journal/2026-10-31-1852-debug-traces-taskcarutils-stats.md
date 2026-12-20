# Debug-compiler traces on TaskCarUtils (#171) and Stats (#133): no byte change

## Done

- Ran the assertions-enabled r15c build (`build/clang-r15c-build/cc-debug.sh`) on the three near-misses the last
  passes pinned to compiler decisions. None matches yet; what the traces showed is in each draft's first comment.
- **#133:** `wip/Code/Core/Stats.cpp`'s inlined helpers follow the DWARF now (dwcmp on `ConstructStatLine` is clean):
  `MaxListenTime`/`FavouriteStation` and `MinListenTime`/`LeastFavouriteStation` in the DWARF's declaration order, and
  `GetPercentageProgress`'s `Percentage = MIN(Percentage, 100.0f);` (the clamp's `vmin` is at 875:15, the `MIN`
  macro's column; not `CMaths::Min`, not an `if`). Still 50/51, same bytes.

## Learned

- **`GetNearestCarPassengerDoor` (1092/1008) is a bool phi web sliced from the wrong end** (corrected in
  `2026-10-31-2001-traces-follow-up.md`: the original slices from the same phi; its three failing edges share one block)
  (`docs/symptoms/bool-phi-web-sliced-from-a-later-merge.md`): `-debug-only=instcombine` shows `SLICING UP PHI` start
  at `bFreeDoor.1` (the merge after the tandem/front if-else, reached first by InstCombine's DFS through the else),
  leaving `bFreeDoor.0` an `i8` phi read through `extract.t`, the cmp/movne normalisations. `int bFreeDoor`
  (diagnostic) gives 1020 with the original's registers (r5 for the flag, fp/sl for the bools, the `[r7+16]` reload).
  `UsesTandemSeating()`, the line-74 `if`, and swapping the tandem/front blocks didn't change the slicing.
- **`GetPositionToOpenCarDoor` (904/908):** `-debug-only=simplifycfg` shows the pre-inliner SimplifyCFG's
  `FoldTwoEntryPHINode` fold the rear test and then the front test (`FOUND IF CONDITION! %43 = icmp eq i32 %42, 10`)
  into selects; the original still has the front branch at JumpThreading, which threads the `&& AnimGroup == 101`
  true edge (LVI knows `(iDoor|2) == 11` there) to the rear select. The `movs r1, #0x65` is GVN: load PRE makes the
  907 AnimGroup load a phi and `propagateEquality` rewrites the true-edge incoming to 101
  (`docs/symptoms/gvn-pre-phi-rewritten-to-the-compared-constant.md`); `bRearDoor & (AnimGroup == 101)` removes it but
  not the selects. 15 iOffsetType chain shapes stay at 904; `-phi-node-folding-threshold=0/1` doesn't change it
  either. bRearDoor's `DW_AT_const_value 0` comes out of the draft as it is (no `= false` needed). Line 883's orr is
  at column 75, past the end of `if (bRearDoor && vehicle.pHandling->AnimGroup == 101)`: unexplained.
- **`ConstructStatLine` (11824/11920):** `-debug-only=regalloc` (the vregs from `-print-after-all` dumps: the -99 is
  the `t2MOVi16 65437`, Index the vreg compared with LineID's copy 56 times, coalesced with the return value) gives
  the -99 spill weight 2.325e-4 (halved: rematerialisable) and Index 2.387e-4. A heavier interval (3.3e-3) takes the
  -99's R8; the -99 then can't evict Index (2.6% heavier) and is split and rematerialised. The original's outcome
  needs Index lighter than the -99: its loop body's block frequencies or Index's use/def count differ a little.
  The helper shapes above didn't move the weights. Measuring weights (compile with
  `-debug-only=regalloc`, grep `selectOrSplit ...%vregN ... w=`) makes trying shapes cheap: 0.5 s per compile.

## Next

- #171 GetNearestCarPassengerDoor: find what makes the first InstCombine visit `bFreeDoor.0` first (a CFG whose DFS
  reaches the tandem path's merge before the shared one), checking `SLICING UP PHI`.
- #171 GetPositionToOpenCarDoor: what keeps `FoldTwoEntryPHINode` off the front test (more than 3 phis at its merge,
  an incoming value it can't speculate) and makes the 883 AnimGroup load dominate before GVN; explain 883:75.
- #133 ConstructStatLine: IR surgery with `!prof` on the loop body's branches to see which block frequencies push
  Index's weight below the -99's, then the source order that gives them (`&&`/`||` order in the macros' tests, the
  `details`/`SafeToShowThisStat` tests).
