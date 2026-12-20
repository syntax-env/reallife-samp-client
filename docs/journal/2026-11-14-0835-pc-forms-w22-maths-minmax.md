# 2026-11-14: `CMaths::Min`/`Max` as an `if` and two returns, after the class (#2512, wave 22)

## Done

Put the PC form of #2512 into Android's `Maths.h`: `Min` and `Max` are declared in the class and defined after it
as `inline float CMaths::Min(float v1, float v2) { if (v1 < v2) return v1; else return v2; }` (and `>` for `Max`),
replacing the in-class ternaries. Checked against both Android builds before deciding:

- `make` and `make ARCH=arm64` stay identical. More than that: of the 393 objects that recompile, the 112 whose
  bytes change (armv7 and arm64 alike) differ only in their debug sections (`llvm-objcopy --strip-debug` of the
  before and after objects compares equal), so not even a discarded COMDAT copy changed.
- `tools/dwcmp.py -a --inlined --types --scopes` over those 112 objects gives the same output before and after, on
  both architectures (no inlined call, local or location list moves).
- The line rows: in every function of those objects with an inlined `Min`/`Max` (found from our DWARF's
  `DW_TAG_inlined_subroutine`s), the sequence of Maths.h rows mapped to their role (compare, first return) is the
  same before and after, and where the original has `Min`/`Max` rows, the same as the original's (215:9 compare,
  216:3 return; 223:9 and 224:3). The ternary already gave two rows (the `<` and the start of the `?:`); the
  `if` form gives them on two lines, as the original has them.

## Learned

- The original's DWARF says which `CMaths` functions are defined after the class: a definition DIE with a
  `DW_AT_specification` and its own `DW_AT_decl_line` (Sqrt 184, RecipSqrt(float, float) 189, Abs 208, Min 213,
  Max 221, Clamp 233, Eq 244, MultNorm 254, SinTabel 86, CosTabel 91); one with no `DW_AT_decl_line` is defined in
  the class (Sin, Cos, Tan, ASin, ACos, ATan, ATan2, Sqr, RecipSqrt(float), Pow, Log10, Ceil, Floor).
- For an inline as small as `Min`, the in-class ternary and the out-of-class `inline` `if`/`else` give the same
  code everywhere on both targets: the callee is simplified to a `select` before it's inlined.

## Next

- The other functions defined after the class in the original (Abs, Sqrt, RecipSqrt(float, float), Clamp, Eq,
  MultNorm, SinTabel, CosTabel) are still in-class in ours; moving them is the same kind of check (no issue yet,
  same bytes **unconfirmed**).
