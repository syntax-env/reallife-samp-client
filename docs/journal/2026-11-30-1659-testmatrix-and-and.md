# 2026-11-30: TestMatrix's zero tests as `&&` through the row getters (#2034)

**Done:** `TestMatrix`'s three zero tests are now `&&` through RenderWare's `RwMatrixGetRight`/`Up`/`At`, each
preceded by a call to an empty `TestMatrixComponents(y, z)`, instead of the FAKEMATCH bitwise `&`. Both builds are
identical; `cuenums --brief` is 0/0/0 and `dwcmp -a --loclists --inlined --scopes --types --frame` reports `TestMatrix`
OK on both targets. The helper leaves no DWARF. The zero tests' line rows come out in the original's pattern (test row
at the first `&&`, a line-0 row, the stores at 34/31), with every column 6 past the original's (4-space against tab
indentation).

**Decided (maintainer):** the call is a stand-in for whatever read y and z before each test and left no code; the
comment marks it unconfirmed.

**Learned:**
- The `&` form was ruled out by the line table: its rows sit at the condition's start, where the original's are at
  the first `&&`.
- No single-compare or union form fits: the original does three `vcmp.f32`s against zero, reusing the range test's
  loads, and the DWARF has no locals or inlined calls.
- Of all 294 three-comparison orders that mean "all zero", `x == 0 && y == 0 && y == z` and its relatives come
  closest: 508/508 bytes on armv7, with every instruction but the third compare (`vcmp s2, s8` against
  `vcmp s8, #0`). Plain `&&` is 564. So the original's third test block also loads y; LLVM 5's GVN never turns
  `y == z` into `z == 0` (it won't propagate a float zero, because of -0.0).
- `TestMatrix` is never inlined (33 calls in 9 files), and the PC executable has no `TestMatrix`.
