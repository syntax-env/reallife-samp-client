# TestMatrix: the stores were never wrong (#2034)

## Done

- `src/Code/Effects/fxManager.cpp`, `TestMatrix`: the body nests in `if (NULL != pTempMatrix)`, the range test's block
  has no `return`, and the stores are plain floats in the line table's order, x, y, z. The `*(RwUInt32 *)` cast and the
  z-before-y order are gone. One FAKEMATCH is left: the zero tests use `&` instead of `&&`.
- `docs/symptoms/store-address-gep-in-the-stores-own-block.md`.

## Learned

- Store order on armv7: with stores spelled as the draft had them, any order with `y` first or last matched and types
  didn't matter (48 combinations). arm64 only took an integer `x` then `y`, `z` or `z`, `y`.
- Both come from the addresses, not the stores. `MergeConsecutiveStores` needs `x` to have left the candidates, and of
  its conditions only a different base fits: `y` and `z` as `(add (add base, 16), 4)`, GEPs in the stores' own block.
  Hand-moved GEPs in the IR (38 placements) confirm it for armv7: `z`'s must be in the block, above `y`'s store, and
  `y`'s in the block too; `x`'s can be anywhere. That's what InstCombine's sinking leaves.
- The GEPs get there if the range test doesn't dominate the zero tests: no `return` in its block. Jump threading only
  removes that path after GVN. All `bx lr` are at 119:47, which supports this: a `return` would have its own row in the
  identity block.
- With `&&`, `y`'s GEP stays in the `y` test's block until after the `z` test folded into it, so the `y` test can't fold
  into the `x` test (`FoldBranchToCommonDest` takes one bonus instruction) and arm64 gets an `fccmp`.

## Decided

- `&` stays marked FAKEMATCH. It gives the right bytes on both builds, but the line table says `&&`: the first row is at
  the first `&&` (72:50, 89:47, 106:47), `&` gives the condition's start, and one row name comes before it.

## Next

- **Unconfirmed:** the real zero tests. A statement before each test, in the same block, using that row's `y` and `z`
  also matches both builds with `&&` (tested with an empty inline `Dbg(y, z)` call; such a call leaves nothing in the
  DWARF). It fits the 13 free lines before each test (76-88, 93-105) but nothing names it. The stores' `=` columns (34,
  31) are what twelve columns of indentation give, as in our source, but 57:4 and 47:10 point to tabs. The columns are still
  unexplained: the first `&&` is 15 past the plain spelling at two tabs, and 119:47 isn't a `}` in column 1.
