# FAKEMATCH #956: the PostEffects clamps are a nested MIN, no invented function

## Done

- `PE_CLAMP` in `src/Code/Renderer/PostEffects.cpp` is `MAX(MIN(MIN(x, hi), hi), lo)`; the invented `peid()` is gone.
  `Render` and `MobileRender` match on armv7 and arm64. The FAKEMATCH marker
  stays, because the redundant MIN's spelling isn't confirmed (below).

## Learned

- The earlier rounds' "something opaque around x" was a symptom. Taking subsets of the four uses of `x` shows what's
  needed: the first MIN's arm must keep the phi through the module SimplifyCFG, and the MIN below the merge needs a load
  of its own (`peid` on uses 2 and 3 matches, on 1 and 4 doesn't matter).
- The first SimplifyCFG folds a two-entry phi only: a merge with three predecessors stays a branch, without any call.
  `docs/symptoms/nested-min-keeps-a-clamp-a-branch.md`.
- `MAX(MIN(x, peid(hi)), lo)` and round 5's other opaque bounds were misleading: `peid` is `static`, so IPSCCP folded a
  constant argument away. As a plain `inline`, `x >= hi() ? hi() : x` matches too, which pointed at the merge rather
  than at `x`.
- `tools/*.py` aren't all executable in a worktree: `direnv exec . python3 tools/lines.py` works where
  `direnv exec . tools/lines.py` fails.

## Decided

- Marked `// FAKEMATCH:`: nothing in the binary or DWARF shows how the source spelled a MIN that changes no value. A
  macro around a MIN (`CLAMP(MIN(x, 255.0f), 0.0f, 255.0f)`, say) expands to the same tokens. Of the nested spellings
  tried only this order matches, and only with both clamp groups nested. The fourth use of `x` could go without the
  inner MIN (uses 1 to 3 need it), but a macro can't give that shape.

## Next

- #956 only has the spelling left, if anyone finds a clamp macro in another unit that expands the same way. Otherwise
  the user can decide whether a nested MIN of real macros still counts as a FAKEMATCH.
