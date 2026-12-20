# 2026-11-05: arm64, Collision links (#1807)

**Done:** Collision.cpp goes from 56/61 to 61/61 on arm64 and links from source; its row is gone from
`config/nonmatching-arm64.csv`. armv7 stays 61/61, and `make` and `make ARCH=arm64` are identical. No FAKEMATCH.

**Learned:** none of it was a register tie, and no IR edit or LLVM trace was needed. The line table had it all, and
`tools/lines.py --cols` plus counting columns against a candidate line was the whole method:

- The four triangle functions (`TestLineTriangle`, `ProcessLineTriangle`, `ProcessVerticalLineTriangle`,
  `IsStoredPolyStillValidVerticalLine`): the block after the join had two `fsub`s in another order, which the "vertex
  phi" reading had missed. The columns (19, 32, 43, 56, 69, 82, 93) spell `if (((fVertex3A - fVertex1A) * (fInterB -
  fVertex1B) - (fVertex3B - fVertex1B) * (fInterA - fVertex1A)) < 0.0f)` at two tabs, ours had each product's factors
  the other way round. That alone fixed the last two functions; the first two then needed `fVertex1A, fVertex1B,
  fVertex3A, ...` declared in the DWARF's order, not the `3A, 1B, 1A` left from earlier attempts.
  (`docs/symptoms/product-operands-swapped-show-in-a-column-gap.md`.) Why the earlier 1440 declaration orders failed:
  they were tried on the wrong statement.
- The same tabs show the rest of each function from `vecDelta` (or `ZDelta`) on is one block deeper, as the DWARF's
  lexical block says: written as an `else { ... }` after the first `return false;`, which keeps the code and clears
  `dwcmp --scopes` on all four.
- `TestLineBox_DW`: the sign bits are `((p[0] >> 31) << 1)`, not `(p[0] >> 30) & 2`: `>>` at 17 and `<<` at 22
  (`docs/symptoms/arm64-extr-is-a-sign-bit-shift-pair.md`). The earlier notes read those columns as `&` and `>>`.

**Unconfirmed:** the spacing of lines 2213/2214 (one or two extra spaces fit, not worked out). The `if`s of
`IsStoredPolyStillValidVerticalLine` are six lines apart in the original, which looks like three `if (...) { store;
return false; }`, but that form differs from +0x284 on both builds; the `&&` form is kept, and matches.

**Next:** nothing left for this unit. The method is worth trying first on the other near-misses: `lines.py --cols`
and count, before any IR.
