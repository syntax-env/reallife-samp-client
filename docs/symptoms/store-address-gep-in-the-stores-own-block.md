# Stores to a struct member's fields come out as if the first had another type or order

Family: 4.3

**Symptom:** a run of constant stores to `p->member.x/y/z` (`member` not at offset 0) only matches with the first store
written as an integer (`*(int *)&...`) or the stores out of line-table order, while the same run on a member at offset
0 matches as written. arm64 merges `y` and `z` into one `str x`/`stur x` and leaves `x` alone; armv7 assigns the
constants the other way round. `TestMatrix` (#2034): `up` and `at`, not `right`.

**Try:** look at where the stores' addresses are computed, not at the stores. If a GEP sits in the stores' own block,
SelectionDAGBuilder makes `(add (add base, 16), 4)`, and until the combiner reassociates it `x` (`add base, 16`) has
another base than `y` and `z`: `findBetterNeighborChains`, `isAlias` and `MergeConsecutiveStores` don't see `x`. An
address from a dominating block goes through CodeGenPrepare's sinking and is flat (`add base, 20`), so the three merge
and unchain together. Offset 0 members are flat either way. armv7 also needs `z`'s GEP above `y`'s store, which
InstCombine's sinking gives (it inserts at the top of the block). So suspect what stops the earlier uses of the same
fields from dominating the stores: in `TestMatrix` the range test has no `return`, its block falls through and jump
threading removes that path only after GVN, so its GEPs never replace the later ones. A `return` the line table doesn't
show (every `bx lr` on the function's last line) is the sign. `tools/idiff.py` won't show this; compare the IR's GEP
positions, and move them by hand to test (`tools/cc-debug.sh --ir`).
