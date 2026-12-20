# 2026-11-01: CRope::Update's hook block belongs inside `if (pWeightPhys)` (#134)

**Done:** `wip/Code/Core/Ropes.cpp`'s `CRope::Update` (the chunk's last function) moved from 5432 to 5464 bytes of the
original's 5468. With registers and immediates ignored the instruction sequences agree 0.867 (0.857 before);
`tools/idiff.py`'s own ratio drops (0.798 -> 0.715) only because the registers moved. Still 19/20, still in `wip/`.

- The hook-follows-the-carried-object block (`if (m_pWinchCarriedObject) { hook matrix, speed, position }`, lines
  725-729) is the last statement inside `if (pWeightPhys) { ... }`: 725:9 is an `if (` condition four tabs deep,
  one deeper than 676:8 (`if (pWeightPhys)`) and 738:8, and the original's null-`pWeightPhys` path branches straight
  to line 738's load (`0x412e9a: beq.w 0x413236`). With the block outside, ours re-tested the member on that path
  and GVN turned line 738's load into a phi (null, reload). Logic: for a null `pWeightPhys` the carried object is
  null too, so behaviour is the same; the shape is the original's.
- Line 981 is `GetUp() = -Temp` with `Temp` a plain copy of `GetRight()` (979): the DWARF's inlined
  `operator-(const CVector &)` is at 981. Same bytes.

**Learned:**

- Comparing instruction sequences with registers and immediates blanked and branch targets dropped (difflib over
  `tools/lines.py` output) separates structure from register renaming; it is how the 36 bytes were placed: the
  pickup switch, the ped and vehicle loops and the objects loop, all register allocation, plus the hook block.
- The original reloads `m_pWinchCarriedObject` for case 2's ped test and case 7's objects test where ours forwards
  line 738's value. In ours the first JumpThreading (before GVN) threads case 2 through `if (bPickUpCars)` to the ped
  test, so GVN finds the load fully available; the original's reload means that merge wasn't threaded before GVN
  (JumpThreading's `ThreadEdge` refuses a loop header or a block costing more than 6 instructions), leaving the ped
  load with the vehicle code's three exits as unavailable predecessors, which GVN's load PRE doesn't handle. A
  volatile read (experiment only) gives the reloads: 5476 bytes, 0.871 register-blind, so it's part of the gap.
  **Unconfirmed** which source shape blocks the early threading; tried and identical: `default: break;`, no
  `case 5`, `bPickUpCars == true`, `== NULL`, the vehicle type tests reordered.
- Greedy's trace (`tools/cc-debug.sh ... -mllvm -debug-only=regalloc`) for the vehicle loop: the flags' region split
  finds R12 and LR free inside the loop (cost 0.0615 each, a tie, against 0.087 for R3), so ours keeps two flags in
  ip/lr; the original keeps the flags on the stack there and gives r12 to -2566 (ConstantHoisting's base constant,
  materialised in the switch block in both builds), lr to the model-info table and r2 to ~0x172.
- Line 829's columns (71, 137, 146) fit `CAR || (BIKE && !pVehicle->pDriver) || ...`; LLVM turns the three vehicle
  type tests into one switch, so the order doesn't change the code (left as it was).

**Next:** find what keeps the merge after the pickup switch from being threaded before GVN (a statement or shape
between the switch and `if (bPickUpCars)` that the line table doesn't show, or a loop header); then the vehicle
loop's register allocation. The draft's first comment has the details.
