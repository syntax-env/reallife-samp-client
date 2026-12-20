# Code/RwStuff VisibilityPlugins.cpp from source (#151)

## Done

- `VisibilityPlugins.cpp` moves from `wip/` to `src/`: 88 of 89 functions match. `RenderObjNormalAtomic` is the same
  size and taken from the original (`config/nonmatching.csv`).
- The three vehicle alpha callbacks match with the cull test's conditions in another order (see Learned).

## Learned

- The callbacks' `if (dist > cull && dot > 0 && !(flags & DONTCULL) && angle < 0.2)` compiles to the original's
  branches only as `dist > cull && !(flags & DONTCULL) && angle < 0.2 && dot > 0.0f`; found by trying all 24 orders
  and the nested-`if` splits. Extended `condition-chain-sinking`.
- `RenderObjNormalAtomic` matches with an inlined `DotProduct(CVector, CVector)`, but the DWARF lists no inlined
  calls in it (only `pAtomMatrix`, `result`, `len`, `dotProduct`), so that would be a FAKEMATCH; it went to
  `nonmatching.csv` instead.

## Next

- The other `wip/` units, then the next chunks.
