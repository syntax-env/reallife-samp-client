# 2026-10-31: Bmx.cpp matches (the MIN macro); boat's BlowUpCar traced

Chunk #186 (Code/Vehicles 3/11), with the assertions-enabled build of the original compiler (`cc-debug.sh`).

## Done

- `CBmx::ProcessAI` matches, so `Code/Vehicles/Bmx.cpp` moved to `src/` (37/37 functions, `make` identical). Two
  source changes, both from the DWARF and the line table:
  - the lean forces' `Min` is the `MIN` macro, not `CMaths::Min` (`tools/dwcmp.py`: `CMaths::Min` is an inlined
    call only ours had). 2848 to 2836 bytes, 798 of 799 instructions aligned;
  - the sprint push is `fBoostPercentage * 0.25f * m_fMass * 0.008f * CTimer::GetTimeStep() * GetMatrix().GetForward()`
    (the `CTimer` multiply's column, 81, is the last on line 483): the last instruction, one `vmul`'s operand order.
  - The file's globals are defined where their `decl_line` puts them (after the destructor; `fHackedBunnyHopTimer`
    first): defined at the top, the data sections came out in another order (two `$d` swapped in `.symtab`).
- `CBoat::BlowUpCar` (still from the original, `config/nonmatching.csv`): the detached-part block now has the
  original's locals and scope (`pCurrentAtomic`, `ppAtomicData`, `pComponent` in one block, early `return`s: lines
  1395/1398/1400 are at two tabs) and `RefModelInfo(m_nModelIndex)` (no inlined `GetModelIndex` at 1405:28).
  `tools/dwcmp.py` is clean; no byte change.

## Learned

- What the traces showed for ProcessAI: with `CMaths::Min`, the pre-inline SimplifyCFG (the one after the first
  InstCombine) sinks both lean-back arms' whole expression into the join (constants become phis, then selects); the
  `ApplyTurnForce` block has two unconditional predecessors. IR surgery on the final IR (a diamond with the two
  `fmul`s, `-mllvm -arm-atomic-cfg-tidy=false`) reproduces the original's arms but not its join: Reassociate (before
  GVN) had already swapped the join's multiply operands, as the arms and the join were one block when it ranked them.
  With `MIN(...)` the trace shows both arms whole through every IR pass to instruction selection (the macro's `?:`
  with a call in one arm is a branch); BranchFolder tail-merges them from the `vadd` (merged location null: line 0,
  and the shared multiplies have no line), the lean-forward arm joins at the `vsqrt`. The journal of 2026-10-31-1503
  read it right ("tail-merged at machine level"); the missing piece was the macro.
  (`docs/symptoms/min-macro-ternary-keeps-if-else-arms-apart.md`.)
- SimplifyCFG in r300080: `DILocation::getMergedLocation` returns null for two different lines (same file, line and
  column keep the first: inlined header lines survive a merge), and sunk or hoisted calls keep the first copy's
  location. The post-RA scheduler runs for this target (generic ARMv7); the MachineScheduler too.
- Reassociate swaps a commutative pair when the right operand ranks lower; loads rank by position in their block
  (`docs/symptoms/multiply-order-from-reassociate-ranks.md`).
- BlowUpCar's last difference (4 instructions): ours keeps a scheduling chain edge from the store of `vecTemp.x` to
  the load of `GetUp().y` (`vecTemp` escapes into `Normalise`, the up vector is read through the loaded `m_matrix`
  pointer); the original loads everything before the first store. Not found: what lets the original's schedulers
  move that load (an alias fact or the IR order).

## Next

- BlowUpCar: find why the original has no store-to-load dependency in the `+=` (the post-RA scheduler's chain edges:
  `-debug-only=post-RA-sched`, or `-print-after-all` on the block `if.then62`).

- `Code/Vehicles/boat.cpp`: builds from `src/`, 1 function from the original (`config/nonmatching.csv`)
- `Code/Vehicles/Bmx.cpp`, `Code/Vehicles/CarCols.cpp`: build from `src/`
