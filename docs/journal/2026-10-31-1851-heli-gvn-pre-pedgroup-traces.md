# 2026-10-31: UpdateHelis matches (Heli.cpp to src/, closes #188); PedGroup near-misses traced (#157)

**Done:** `CHeli::UpdateHelis` matches, so `Code/Vehicles/Heli.cpp` builds from `src/` (38/38, `make` identical on the
first try; both units of #188 now build from source). PedGroup's two near-misses traced with the debug compiler; no
byte change there, the findings are in the draft's first comment.

**Learned:**
- UpdateHelis (`-debug-only=jump-threading`, `gvn`, `-print-after-all`): the late JumpThreading threads the both-slots-full
  path (`if.else`) into the removal loop's body at cost 4 (three GEPs of the `FindPlayerCoors` temporary and the
  `icmp`, against the threshold of 6), after its own load PRE took `pHelis[0]` from the slot test's load
  (`FindAvailablePtrLoadStore` reaches it within its 6 instructions). The threshold isn't what differs: the
  original's reload of `pHelis[0]` (0x573080) has no line-table row, and only GVN's load PRE inserts a load without a
  DebugLoc. GVN refused in ours because two predecessors (both `RegisterReference` calls) lacked the value. With a
  block joining the three paths (an empty loop: LoopDeletion leaves its preheader until GVN), GVN does the PRE and
  there's nothing left to thread: 1040 bytes, all 38 functions. `asm volatile("")` there gives the same bytes but
  a row for the reload; the loop gives the original's rows. The loop's form is a guess: FAKEMATCH, #966. Symptom:
  `docs/symptoms/reload-without-a-row-is-gvn-pre-into-a-deleted-loops-preheader.md`.
- UpdateHelis's DWARF: the counter the fourth loop decrements is `Allowed` (r9 from 0x572ff8), not `ReqNumHelis`;
  writing `Allowed = ReqNumHelis` changes no byte (earlier sessions saw the same).
- ComputeResponseLeaderExitedCar: IR surgery on the `== 15 || == 16` form's optimised IR (the i8 range test replaced
  by the same in i32) matches all 716 bytes. The original built the range on i32 before InstCombine narrowed the
  compares, yet kept the two-branch `||` CFG: one-branch forms (switch, `(UInt32)(A - 15) <= 1`) make InstCombine
  canonicalise the inner fire tests' branches the other way, which reorders the four hoisted vtable values' spills.
  `A - 15 == 0 || A - 15 == 1` matches but contradicts the columns (not committed).
- ComputeResponseLeaderEnteredCar (`-debug-only=loop-simplify`): SeparateNestedLoop splits the while loop on
  iSeat's phi and `placeSplitBlockCarefully` puts `while.cond.outer` after `if.end161`, the first outer predecessor
  whose next block is in the loop; that layout makes ISel invert the latch compare (`cmp #5; ble`).

**Next:** #157: a source shape that keeps the outer header elsewhere (EnteredCar) and one that ranges on i32 with
two branches (ExitedCar, columns 11/17/71 at line 1932); the `.bss` order of `ms_groups` wasn't looked at.
