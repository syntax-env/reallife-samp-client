# 2026-11-03: PedGeometryAnalyser's line-of-sight test matches (#1216)

**Done**
- Both clipping branches compute `t` as
  `-(DotProduct(v1, normals[i]) + ds[i]) / fDot`, rather than `-f1 / fDot`.
  This fixes the six reversed operands in `FromAdd` and removes the object's last
  row from `config/nonmatching.csv`.
- The actual Windows r15c compiler matches all 40 functions (15630/15630 bytes).
  `dwcmp --types --scopes --frame --loclists --inlined` is clean, formatting passes,
  and grafting the whole compiled object without function overrides into a verified
  relink graph produces a library byte-identical to the original. SHA256:
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.

**Learned**
- The line-table lead was the width of the expression for `t`: lines 1490 and 1502
  put unary minus at column 22 and division at column 58. A short `-f1 / fDot`
  does not account for that separation; the full plane-distance expression does.
- The repeated dot product survives until Reassociate. Its component and `ds[i]`
  loads make the division and scaled `wt` rank after the `v1` loads, so Reassociate
  leaves `v1 + wt` in the required order. GVN subsequently merges the repeated
  plane-distance expression with `f1`; the emitted code contains no extra work.
  The pass dumps confirm both steps.
- Recomputing only one branch fixes exactly that branch's three additions. Doing
  both matches the whole object. Changing the side-classification branches or
  introducing a temporary sum was unnecessary.
- This corrects the earlier claim that `v1` must come from an earlier block.
  LLVM's `getRank` has an early exit when a rank equals the block's base, but that
  is not a universal cap: a memory instruction's rank can exceed the base and
  propagate through dependent arithmetic.

**Next**
- Submit the verified source and documentation changes for #1216.
