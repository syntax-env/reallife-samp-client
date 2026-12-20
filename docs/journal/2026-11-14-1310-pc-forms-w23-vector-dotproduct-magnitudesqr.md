# 2026-11-14: `DotProduct` as a friend of `CVector`, `MagnitudeSqr` defined after the class (#2527, #2554, wave 23)

## Done

Put two PC forms into Android's `src/Code/Maths/Vector.h`, as the original's DWARF has them:

- **#2527:** `DotProduct(const CVector &, const CVector &)` is a `friend` defined inside `CVector`, after
  `Magnitude2DSqr` (`friend float DotProduct(...) { return (v1.x * v2.x + v1.y * v2.y + v1.z * v2.z); }`), instead
  of a free inline after the class. The original declares it at Vector.h:33, between `Magnitude2DSqr` (31) and
  `operator+=` (38); its abstract `DW_TAG_subprogram` is a child of the compile unit (not of the class), with no
  `DW_AT_specification`, and no copy of `_Z10DotProductRK7CVectorS1_` is in `.symtab` on either architecture. Ours
  comes out the same: a CU-level DIE, the same mangled name, no symbol.
- **#2554:** `CVector::MagnitudeSqr` is declared in the class and defined after it, at the end of the header
  (`inline float CVector::MagnitudeSqr() const { return (x * x + y * y + z * z); }`). The original has 347
  declarations at Vector.h:30 and 135 out-of-class definitions at 176 (sum's rows on 178).

Checked each change against the build before it, on both targets:

- `make` and `make ARCH=arm64` identical; `tools/verify-pr.sh --ref HEAD` passes.
- Every recompiled object (#2527: 343 armv7 and 344 arm64; #2554: 135 each) differs only in its debug sections:
  `llvm-objcopy --strip-debug` before and after compare equal, so no code changed, discarded COMDAT copies included.
- `tools/dwcmp.py -a --inlined --types --scopes` over all of them: the same output before and after, except Vector.h
  line numbers in 15 files that moved with the header's lines (`call extra CVector::CVector ours line 107` becoming
  104 and so on; every changed number is explained by the line shift).
- Whole line tables, with the old rows mapped to the new layout (lines shifted, DotProduct's/MagnitudeSqr's columns
  moved to the new line): identical in 672 of 687 objects for #2527 and in 269 of 270 for #2554; the rest differ only
  in `is_stmt` flags (below).
- Against the original: in 316 functions with DotProduct rows, 265 have the same column sequence as the original's
  Vector.h:33 rows (ours 3 columns to the right: four spaces against a tab), 44 differ only in which operand a
  component's load is attributed to (77/84, 91/98, 105/112: `v1.x` against `v2.x`), 7 otherwise. For MagnitudeSqr,
  721 of 722 functions with rows on either side have the original's column sequence on 178 (columns mapped from
  our spacing to the original's `x*x + y*y + z*z`), but `CCollision::SphereCastVersusVsPoly`, where the original
  inlines `MagnitudeSqr` and ours doesn't. All of these differences are there before the change too.

## Learned

- LLVM 5 sets a line row's `is_stmt` when the line number differs from the previous row's, without comparing the
  file. Renumbering a header's lines can therefore add or drop `is_stmt` on rows next to another file's row with the
  same number (QuadBike.cpp:112 next to Vector.h:112, Physical.h:111 next to Vector.h:111). Only the flag changes.
- In an out-of-class member definition, the DIE carries `DW_AT_specification` and its own `DW_AT_decl_line`, but no
  `DW_AT_decl_file` when the file is the declaration's: a scan that keys on `decl_file` misses them.
- The original also defines `CVector::operator+=` (129), `operator-=` (138), `operator*=(float)` (147) and
  `operator/=` (165) after the class (in-class declarations at 38-42); ours still has them in the class.
- Some units' DWARF name the header `Maths/vector.h` (lower case), others `Maths/Vector.h`.

## Next

- Move `operator+=`, `-=`, `*=(float)` and `/=` after the class the same way (no issue yet; same bytes
  **unconfirmed**).
- The 44 functions whose DotProduct component loads are attributed to the other operand (e.g.
  `CAEAudioEnvironment::GetPositionRelativeToCamera`, `CColTrianglePlane::Set`, `CCarCtrl::SlowCarDownForObject`,
  the `CCollision` triangle tests) may pass the arguments in the other order: an intent item, **unconfirmed** (check
  with `tools/lines.py --cols` after swapping one call's arguments).
