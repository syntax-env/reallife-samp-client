# 2026-10-31: Floater's ProcessBuoyancyBoat matches (chunk #187 closes)

**Done:** `Code/Vehicles/Floater.cpp` moved to `src/` with all 11 functions matching and `make` identical; every
unit of chunk #187 now builds from `src/`. `cBuoyancy::ProcessBuoyancyBoat` (920 vs 916, ApplyTurnForce's offset
vector copied with ldrd/ldr where the original has ldm/stm) took three changes:

- **The entry branch's probability (FAKEMATCH).** IR surgery as in PR #882: `!prof` weights on each conditional
  branch in turn. Only the `if (CWaterLevel::GetWaterLevel(...))` branch mattered: any weight from 3:2 towards the
  body gives the original's allocation (the offset words land in r0, r5, r6 and the post-RA load/store optimiser
  makes ldm/stm); 50/50 (ours) and 6:5 don't; no other single branch or pair does. In the source,
  `__builtin_expect(..., 1)` around the call gives it. No natural shape found: LLVM 5's BranchProbabilityInfo
  gives an `i1` call result no heuristic weight (the zero and pointer heuristics need an `icmp`), and `== true`,
  `!= false`, `!= 0`, an early `return false`, `else return false` with the tail outside the `if`, a result
  variable, `?:`/`||` returns all keep 50/50. Marked `// FAKEMATCH`; the cleanup issue couldn't be created from
  the session (its proposed text is in the PR).
- **The switch's case order** (`case 484`, `472/473`, the Speed cases, `default`): the literal pool's GOT words
  for the four volume-distribution tables were in another order, hidden by the size difference
  (`docs/symptoms/switch-case-order-sets-literal-pool-order.md`). Three of the 24 orders match; this one has the
  default last.
- **The DWARF's local order** (x, fCurrentVolume, i, ... in the original): `for (x = MinLimits.x, i = 0; ...)` and
  `float fCurrentVolume = 0.0f;` reproduce it (no code change; ours listed i, x, ..., fCurrentVolume).

**Learned:**
- Recompiling optimised IR (`tools/cc.sh --c f.ll`) runs the -O2 pipeline again and flipped commutative `vmul`
  operands here; that was an artifact. Emit the IR with `-Xclang -disable-llvm-passes` (as the and-operand-order
  symptom says) or confirm the winner in the source.
- The line table's columns in this function don't follow the block structure (the `if (WaterLevelStatus != ...)`
  body and `if (bIsBoat)` sit at their enclosing block's depth while the DWARF's lexical blocks put them inside):
  the original's indentation isn't reliable evidence here.

**Next:** the cleanup: a source shape that biases the `GetWaterLevel` branch towards the body without
`__builtin_expect`.
