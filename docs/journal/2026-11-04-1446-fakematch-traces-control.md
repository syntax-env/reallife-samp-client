# FAKEMATCH cleanup (traces): carctrl, stuntjump, phones, script8

Compiler-trace round on #819, #1015, #1162 and #233. None closed; each FAKEMATCH
comment now names the deciding pass and its inputs.

## Done

- **#819 `CCarCtrl::GenerateCarCreationCoors2`.** Natural form (region test first, `CurrentNode = NewNode;` at the
  loop's end) traced with `-print-after-all` and `-debug-only=sroa`: the split into two phis survives because
  `FoldPHIArgOpIntoPHI` needs single-use incoming `lshr`s and the latch's is shared with the inlined
  `FindNodePointer(NewNode)`'s argument extract (EarlyCSE). IR edit: one i32 phi + `lshr` in the header + whole
  copies from the phi gives 2924/2924 on armv7. Symptom `struct-copied-across-loop-keeps-half-phi.md`.
- **#1015 script8 case 1456.** MBFI's scaling: min block is case 1415/1416's AddToMovingList (3/32 of a case), so
  the tie's integers are 53/26 and truncation decides it. A scan of all 78 branches with single `!prof` edits
  (20:12, 12:20, 1:1; full module, codegen only, 0.5 s each) flips it only from case 1456's own branches. Why the
  first test isn't in the merged `or`: InstCombine sinks the second term's `+ 0.01` into its block, which then fails
  `FoldBranchToCommonDest`'s bonus limit. Symptom `sunk-and-term-operand-keeps-first-test-unmerged.md`.
  **Corrected:** the fix was the enclosing `if`'s arms swapped, see `docs/journal/2026-11-04-1741-arm64-control-fx-fluff.md`.
- **#1162 stuntjump bRestore.** `SliceUpIllegalIntegerPHI` follows users from the first-visited phi only; the final
  join's phi dominates the test's trunc, so no branch order saves a promoted bool. Still the `SetRestore` helper.
- **#233 phones case order.** With the line-order switch every IR pass's output is the same as the FAKEMATCH's but
  for the case list; the code differs from instruction selection on (blocks selected in RPO, so the successor order
  sets the literal pool). No IR pass to steer.

## Learned

- `-mllvm -debug-only=block-freq` prints `float-to-int: min, max, factor`; the last one before
  `block-placement` output is what MachineBlockPlacement uses. Block ints are `floor(freq * 8 / min)`.
- A `!prof` scan over a function's branches on the optimised full module (no `irfunc.py` cut, which changed this
  function's bytes through tail calls) is cheap and shows whether a layout tie can come from elsewhere.

## Next

- #819: find source whose loop-back value is extracted only for the copy (or keeps CurrentNode one slice).
- #1015: a source spelling that keeps `temp_float3`'s adjustment in the first test's block (a second use?) so all
  eight terms merge; the second `&&`'s column (57, one more than ours) may be the same clue.
