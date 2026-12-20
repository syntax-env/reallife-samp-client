# 2026-10-30: PedDebugVisualiser and PedAttractor from source (#156)

## Done

- `Code/Peds/PedDebugVisualiser.cpp` moved to `src/` (16/16). `VisualiseNearbyAttractors` matched with an empty
  `for (i = 0; ...)` loop after the sector loops, declaring the function-scope `int i` the DWARF lists at line 309
  (`docs/symptoms/unused-function-scope-local-is-an-empty-loop.md`).
- `Code/Peds/PedAttractor.cpp` moved to `src/` (82/83, plus `CPedAttractorManager::RegisterPed(..., SArray &)`
  in `config/nonmatching.csv`, same size). `CPedAttractor::SetTaskForPed` matched once `SArray::Add` copy-constructs
  the element with a placement new (`Core/SArray.h`): an assignment of a non-POD class copies only its data size,
  so the original's padding copy never appeared (`docs/symptoms/struct-padding-copied-into-an-array.md`).
- `RegisterPedWithAttractor`'s FAKEMATCH (an uninitialised manager pointer for `this`) wasn't needed: a plain
  `RegisterPed(...)` call matches, with DeadArgElim passing undef for the unused `this` (already in
  `argument-left-unset-at-a-call.md`). Checked against the old `SArray.h` too.
- The unit's constant definitions (`ms_iMaxSlots` and the rest) moved below `CPedAttractor`'s constructor: the
  original's `.data.rel.ro` (the vtables) comes before its `.rodata`, which swapped two `$d` symbols in `.symtab`
  otherwise (the §4.10 row on `$d` mapping symbols).

## Learned

- The line table's columns identified the container's copy as a placement new: two rows for `SArray.h:61`, at
  column 3 (the statement) and 28 (the constructor expression).
- `make` stays identical with the new `SArray::Add`; it only changes code for element types with constructors and
  tail padding.

## Next

- `RegisterPed(..., SArray &)`: the type switch's `default:` (NULL) is laid out right after the found check in the
  original (`movs r5, #0; b` with line 0) and the Add slot's address is a separate `add`; default-first didn't
  move it.
