# 2026-11-14: `CPlaceable::GetPosition` after the class, `CTaskComplexSequence`'s members last (#2596, #2598, wave 24)

## Done

Put two PC forms into Android's headers, as the original's DWARF has them:

- **#2596 (`src/Code/Core/Placeable.h`):** both `CPlaceable::GetPosition` overloads are declared in the class and
  defined after it, as an `if` and two returns with no `else`
  (`inline CVector &CPlaceable::GetPosition() { if (m_pMat) return m_pMat->GetTranslate(); return
  m_transform.GetTranslate(); }`, the const one first), replacing the in-class ternaries. The original declares them
  at Placeable.h:75/76 and defines them at 127/137, with every inlined copy's rows at 129:5/139:5.
- **#2598 (`src/Code/Task/TaskBasic.h`):** `CTaskComplexSequence`'s data members moved after its methods, at the end
  of the class under their own `private:` (the original's DWARF: methods at 2087-2199, members at 2215-2224).

Checked each change against the build before it, on both targets:

- `make` and `make ARCH=arm64` identical; `tools/verify-pr.sh --ref HEAD` passes.
- #2596: 236 units depend on Placeable.h; 147 objects change on each architecture, all only in their debug sections
  (`llvm-objcopy --strip-debug` before and after compare equal), so no code changed, discarded COMDAT copies
  included. `tools/dwcmp.py -a --inlined --types --scopes` over all of them gives the same output before and after
  but for GetPosition's own line numbers in two files (`call extra CSimpleTransform::GetTranslate ours line 96` now
  190 in `carai.o`, `CMatrix::GetTranslate` 189 in `Vehicle.o`; on arm64 dwcmp's guess `(ours ~97)` becomes
  `(ours ~190)`, the original's 141 matched to the right line).
- #2596's line tables, with Placeable.h's later rows shifted by the 16 lines the definitions add and GetPosition's
  rows mapped to their role (the `m_pMat` test, the `m_pMat->` return, the `m_transform` return): identical in 91
  armv7 and 80 arm64 objects; 3 arm64 objects differ in `is_stmt` flags only, and the rest (56 armv7, 64 arm64) only
  in duplicate rows: the `if` form leaves a second row at the same `m_pMat` test (same line and column, another
  DILocation) where the ternary left one. In every function of those objects whose number of GetPosition rows
  changed, the new count is the original's (129:5/139:5 rows), and none keeps the old one: 150 of 151 armv7 function
  copies (the other is one object's COMDAT copy of `CTaskComplexSeekEntity<CEntitySeekPosCalculatorXYOffset>::
  ControlSubTask`, 22 rows before and 23 after against the original's 14, where other objects' copies go from 13 to
  the original's 14) and all 159 on arm64.
- Against the original row by row (GetPosition's rows as role sequences, duplicates included), in every function of
  42 of the 147 objects (a third, the big script and save units left out): the same sequence as the original's in
  all 342 functions with GetPosition rows, on both architectures (`CWidgetButtonEnterCar::SetEnterCarVehicleType`:
  three rows at the test, each followed by GetRight's, as the issue has it). Neither side has rows on the return
  lines: the loads there are folded into the select. Our column is 9 where the
  original's is 5: four spaces and `if (` against the original's tab and `if(`, the offset earlier waves found.
- #2598: 48 units depend on TaskBasic.h; 10 armv7 and 9 arm64 objects change, only in their debug sections. Their
  line tables are the same with TaskBasic.h's rows keyed by their source text, and dwcmp's output is the same but for
  line numbers after the class (+3). The class's DWARF lists the members first either way (clang emits fields
  before methods), at the same offsets (0x0c-0x3c); only their `DW_AT_decl_line`s now follow the methods', as the
  original's do. `tools/dwarf2h.py lib/armeabi-v7a/libGTASA.so --check-src src`: 568/568 headers compile and match
  the DWARF's layouts.

## Learned

- An inline written as `if (c) return a; return b;` leaves two line rows at the condition where the ternary left
  one: the test's compare and the branch get separate DILocations (same line and column) once inlined, and LLVM
  starts a new row without `is_stmt`. The original has those second rows too, so a function's count of rows on an
  inline's lines can tell the `if` form from the `?:` when both give the same code.
- A class's data members can move anywhere in the class text without changing code or layout as long as their
  access stays the same: clang's DWARF lists fields before methods regardless, so only `DW_AT_decl_line` moves.

## Next

- The original defines the rest of `CPlaceable`'s inlines after the class too (PC's
  `docs/symptoms/2026-11-14-1704-the-originals-getposition-is-an-if-return-after-the-class.md`): GetMatrix 114,
  GetRoll 147, GetHeading 161, GetRight 175, GetForward 182, GetUp 189, SetPosition(x, y, z) 199, SetOrientation 217,
  SetHeading 234, TransformIntoWorldSpace 255 and 266 (SetPosition(const CVector &) and HasFullTransform stay in
  the class). Ours still has them in the class; moving them is the same check (no issue yet, same bytes
  **unconfirmed**: PC says moving them changes its cl 13 code, so Android's clang could differ too).
- `CTaskComplexSequence` in the original also has `SetProgress` (2097), `GetProgress` (2152) and a second `Contains`
  overload (2154) that ours doesn't declare; no unit needs them yet.
