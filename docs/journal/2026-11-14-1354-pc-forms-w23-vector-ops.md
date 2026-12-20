# 2026-11-14: `CVector`'s `+=`, `-=`, `*=(float)` and `/=` defined after the class (#2560, wave 23)

## Done

Put #2560's PC form into Android's `src/Code/Maths/Vector.h`: `operator+=`, `operator-=`, `operator*=(float)` and
`operator/=` are declared in the class (next to `operator*=(const CVector &)`, which was already only declared) and
defined after it as `inline CVector &CVector::operator...`, in that order, after the free operators and the
`Vector.cpp` declarations and ahead of `MagnitudeSqr` (#2554). The original's DWARF has the same shape: declarations
at Vector.h:38-42, out-of-class definitions (`DW_AT_specification`) at 129, 138, 147 and 165, after the free
operators (112-119) and before `MagnitudeSqr` (176). Built on #2567's branch (DotProduct friend, MagnitudeSqr).

Checked against the build before the change, on both targets:

- `make` and `make ARCH=arm64` identical; `tools/verify-pr.sh --ref HEAD` passes.
- 343 armv7 and 344 arm64 objects were recompiled; each compares equal to its old copy after
  `llvm-objcopy --strip-debug`, so no code changed (the explicit `inline` on the out-of-class definitions adds an
  `InlineHint` the in-class ones didn't have, but these bodies were inlined everywhere already; neither binary has an
  out-of-line copy of any of the four).
- `tools/dwcmp.py -a --inlined --types --scopes` on all 687: the same output before and after but for Vector.h line
  numbers in 15 files (`{108 ...}` becoming `{82 ...}`, `ours line 104` becoming 78), each the header's line shift.
- Whole line tables, with the old rows mapped to the new layout (lines shifted, the moved bodies' columns 4 to the
  left): identical in 678 of 687 objects; the other 9 differ only in `is_stmt` flags, the effect #2567's journal
  describes (a header row now numbered like the neighbouring `.cpp` row, or no longer). 99 line-0 rows inside the
  moved bodies kept their column, which moved 4 to the left with the statement.
- Our definition DIEs: `+=` in 68 compile units at Vector.h:119, `-=` 49 at 126, `/=` 13 at 141, the original's
  counts; `*=(float)` 48 at 133, against the original's 50 (below).
- Against the original's rows for the operators' users (rows on the operators' bodies, as line within the operator and
  column): 307 of 315 armv7 functions (300 of 308 on arm64) have the original's sequence, columns 3 to the right
  (four spaces against a tab), before and after alike. The other 8 are the same before the change: 3 functions'
  sequences differ (`CTaskSimpleKillPedWithCar::ProcessPed`, `CCam::Process_Editor`, `CVehicle::FlyingControl`),
  and 5 have `*=` rows in the original and none in ours: `CVector::Normalise` and `NormaliseAndMag` (Vector.cpp),
  `CGlass::WindowRespondsToExplosion` (glass.cpp) and `CTaskComplexHitPedWithCar::CreateFirstSubTask` and
  `ComputeEvasiveStepMoveDir`. The first two units are the 2 missing `*=(float)` definitions.

## Decided

- `operator*=(const CVector &)` stays declared only. The PC repository gives it a body in the gap at Vector.h:156,
  but no copy of it exists on either binary, so nothing on Android confirms the body; an unused inline leaves no
  code or DWARF, so the PC port can add it without changing Android's build.

## Learned

- Moving a header's statements also moves the column of the line-0 rows LLVM 5 attributes to them (99 rows here):
  compare line-0 rows' columns too when mapping old line tables to new.

## Next

- Intent items, **unconfirmed** (same bytes not checked): the original's `CVector::Normalise` and `NormaliseAndMag`
  scale with `*this *= ...` (rows on Vector.h:149-151), where ours writes `x *= invsqrt;` and so on; the same for
  `CGlass::WindowRespondsToExplosion` and `CTaskComplexHitPedWithCar::CreateFirstSubTask` and
  `ComputeEvasiveStepMoveDir` (TaskCollisionResponse.cpp). Check with a scratch copy and `tools/lines.py --cols`.
