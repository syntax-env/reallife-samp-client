# 2026-11-01: RwStreamClose and _rxSelectionSort match; bastream.cpp builds from src/ (#24)

## Done

- `RWMBR/SDK/src/plcore/bastream.cpp` moves to `src/` (9/9). `RwStreamClose`'s memory case is a block with
  `RwMemory *mepMem = (RwMemory *)pData;` and two nested ifs, `if (stream->accessType != rwSTREAMREAD)` then
  `if (mepMem)`: the columns put the test's start (786:21) on the cbz and the `accessType` member (786:29) on the
  load, and the stores at column 39/40 (`=`) are two levels deeper (depth 6). SimplifyCFG folds the nested ifs into
  one `and` whose split branches keep the outer if's location; the machine sinking difference the previous session
  traced came from the `&&` form, not from where `result = TRUE` is.
- `wip/RWMBR/SDK/src/pipe/p2/p2resort.cpp` (chunk #24): `_rxSelectionSort` matches (282 bytes, DWARF locals
  too). Its tests are one `||` chain over three lines (305:26 and 306:26 are the first `||` and the `+`, as written)
  with `keyLo >= keyHi` before `numElements < 2` (symptom `test-with-two-alloca-loads-merged-last.md`); the minimum
  search advances `scan` before each key load; `elem` advances in the do-while's condition
  (`} while (elem += elementSize, --numElements);`: 337:9 is the body's `}`, 338:21 the `+=`); the swap is
  `SWAPELEMENTS(minKeyPtr, elem, elementSize)` with `t1 = *_r` first (symptom
  `swap-macro-arguments-from-the-dwarf-registers.md`). The inner loop's `n != numElements - 1` is a FAKEMATCH
  (symptom `not-equal-loop-bound-skips-lftr.md`; cleanup issue linked from the pull request).
- `_rx_rxRadixExchangeSort`: the same `||` head (the columns 227:26/228:26 fit it; no code change), and the new
  SWAPELEMENTS body takes it from 968 to 966 bytes against 942.
- Chunk #29 (bameshop.cpp): nothing improved. `RpBuildMeshGenerateTrivialTriStrip`'s register swap comes from
  LSR: it creates the counter's IV (`lsr.iv64`) and expands its start in the preheader before the triangle
  pointer's, where the original has the pointer first; statement orders, increment orders and moving the decrement
  to the latch (IR surgery) don't change it.

## Learned

- The assertions-enabled compiler's `-print-after-all -filter-print-funcs` found both `_rxSelectionSort` problems
  quickly: Reassociate's `canonicalizeOperands` (Reassociate.cpp:202) sorts `i1` `and`s by rank before its own
  "don't reassociate i1" exit, and IndVarSimplify adds `%indvars.iv` for an inner bound tested with `<`.
- Emit IR with `cc-debug.sh ... -S -emit-llvm` for surgery: its values keep their names (`%dec`, `%cmp`), so moving
  instructions doesn't break the numbering the release compiler's IR has.

## Next

- `_rx_rxRadixExchangeSort` (966 against 942): check the SWAPELEMENTS calls' arguments against the DWARF
  locations of `_l`/`_r` (lines 145 and 283), and the call to `_repartition` sits in a block at depth 2 (232:13).
- `_rxSelectionSort`'s loop bound: find the `<` spelling that keeps one IV (the FAKEMATCH's cleanup issue).
