# 2026-11-15: `CPool::GetSlot` as an if/else after the class (#2634, wave 25)

## Done

- **#2634 (`src/Code/Templates/Pool.h`):** `CPool::GetSlot` is declared in the class and defined after it, as the
  original's DWARF has it (declaration at pool.h:79, abstract definition at 347): `if (m_aFlags[index] & 0x80)
  return NULL; else return (ReturnType *)&m_aStorage[index];`, replacing the in-class ternary.
- Checked against the build before it, on both targets:
  - `make` and `make ARCH=arm64` identical; `tools/verify-pr.sh --ref HEAD` passes.
  - 194 units recompile; 56 objects change on each architecture, all only in their debug sections
    (`llvm-objcopy --strip-debug` before and after compare equal, discarded COMDAT copies included). The other 138
    don't use GetSlot and come out byte-identical (the declaration keeps the in-class line, so nothing below it
    moves).
  - `tools/dwcmp.py -a --inlined --types --scopes` over the 56 objects: the same output before and after, on both
    architectures.
  - Line rows: every function of 55 of the 56 armv7 objects and the first 336 of `savegame_overlay.o`'s
    (`tools/lines.py` over all of that unit takes too long), GetSlot's rows counted by role (the flag test, the
    `return` statement, the cast, the storage address): 229 of 231 functions with GetSlot rows have the original's
    counts, including all 64 with rows at the cast (352:10) or the `return` (352:3). The other two are
    `CIplStore::HaveIplsLoaded` (8 test rows against 7) and `CIplStore::RemoveIpl` (one cast row too many): in both,
    one instruction that the original puts on the caller's line is on GetSlot's in ours, which is about the caller's
    source, not GetSlot. Before, ours had one-line rows at 166:38/39/78 in every copy, which no copy of the original
    has. arm64 sample (Population.o, PedAttractor.o, entryexits.o): 26 of 27 functions the same,
    `CEntryExitManager::GotoPreviousEntryExit` one test row short (3 against 4).

## Learned

- **The original's text at pool.h:349-352 can be read off the columns.** Across the whole binary its GetSlot rows
  are 349:5 (596), 352:24 (346), 352:10 (82) and 352:3 (10), and none at 350 or 351. A scratch file in the original's
  style (tabs, `if(`) gives exactly these with
  `\tif(m_aFlags[index] & 0x80)` / `\t\treturn NULL;` / `\telse` / `\t\treturn (ReturnType*)&m_aStorage[index];`:
  349:5 is `m_aFlags`, 352:3 the `return` (two tabs, so the return is under an `else` at 351), 352:10 the cast's
  `(` and 352:24 `m_aStorage` after a ten-letter type, `ReturnType` (the class's typedef; GetAt's return at 359:24 has the same column). Without the `else`
  (one tab) the same code gives 352:2 and 352:23. `return NULL;` leaves no row in any copy (the null folds into the
  compare), so line 350 is inferred, not seen. Our 4-space source gives 195:9 and 198:9/16/31 for the same roles.
- As with `CPlaceable::GetPosition` (#2596), the if/return form leaves the same code as the ternary everywhere and
  several rows at the test where the ternary left one; the original's counts follow the if form.

## Decided

- Adopted PC's form, with the `else` and the `ReturnType` cast the columns point to.

## Next

- `CPool::GetAt` is after the class in the original too: declared at pool.h:68, its abstract definition at 355 (its
  rows at 357 and 359:3/24; 359:24 is again `m_aStorage` after a two-tab `return (ReturnType*)&`). Ours keeps it in
  the class; moving it is the same kind of check as this one (not done here).
