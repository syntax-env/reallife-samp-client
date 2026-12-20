# 2026-10-30: World.cpp FillGlobeColPoints IR experiment (#136, still in wip)

Closer pass over `wip/Code/Core/World.cpp` (88/90); nothing new matches, the draft's notes are extended.

## Learned

- `ProcessVerticalLineSectorList_FillGlobeColPoints` (524 bytes against 520): deleting the `CEntity**` phi from our
  optimised IR (loading the entity through a bitcast of the `CPtrNode*` phi instead) and compiling the IR with
  `-Xclang -disable-llvm-passes` gives 520 bytes; what's left then is the loop test's compare order (the original
  compares pNode first, ours KeepUsingThisEntity first). With `-mllvm -print-after-all`, the phi appears in the
  InstCombine after JumpThreading/SimplifyCFG: by then the `||` is already an `or` (built by the module-level
  SimplifyCFG), so nothing threads, and both incoming loads (the head and the next pointer) have one use, so
  `optimizeBitCastFromPhi` fires. `KeepUsingThisEntity || pNode`, `pNode != NULL || ...` and
  `KeepUsingThisEntity || pNode != NULL` change nothing. The while's compares all have column 24, which no spelling
  tried explains (the condition starts at column 9).
- The inlined `GetPtr` (call line 4552) is the only node accessor in the DWARF's inline list; `GetNextPtr`'s load
  was merged into the same `ldrd` and left no range.

## Next

- Find a source shape that keeps the head or next-pointer load with a second use (or the load out of the phi web)
  before that InstCombine; ProcessLineOfSight (same size) can then go in `config/nonmatching.csv`.
