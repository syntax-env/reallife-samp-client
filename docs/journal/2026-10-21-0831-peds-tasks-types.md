# Code/Peds PedTaskRecord.cpp and PedType.cpp from source (#162, part 1)

## Done

- `PedTaskRecord.cpp` (17 functions) and `PedType.cpp` (20 functions) build from source, all matching.
- `pedplacement.cpp` is in `wip/` (3 of 4; `IsPositionClearOfCars(const CPed *)` is left, see its first comment).
- Headers: `PedTaskRecord.h` (new), `PedType.h` (`FindPedFlag` is `GetPedFlag(FindPedType(pString))`, as the DWARF's
  inlined copy shows, not the loop the header had; `CAcquaintance`'s constructor and destructor inline and empty;
  `aPedTypeNames` is a writable `char *[32]` in `.data`), `PedIntelligence.h` (`GetTaskEventResponse` has a local
  `p` and three `GetTask` calls, the physical response first; nothing in `src/` used the old two-call body),
  `TaskBasic.h` (`CScriptedBrainTaskStore::GetTask`).

## Learned

- The emission order settled where `FindPedFlag` lives: `LoadPedData` uses it in four loops, yet `GetPedFlag` comes
  after `FindPedType` and `SetAcquaintances` in the object, which fits an inline header function whose body is
  generated after `LoadPedData`'s.
- `LoadPedData` reads `currentPed` before any assignment on some paths; the original initialises it to
  `PEDTYPE_LAST_PEDTYPE` (32), which shows as `movs r6, #0x20` before the loop.
- `tools/dwarf2h.py` emits `LimbMovementInfo` (PedIK.h) as an empty struct: the first DIE it meets is a declaration;
  the definition (six floats) is in PedIK.cpp's unit. Unconfirmed how many other types this hits; worth a look at the
  extractor (pick the first DIE with `DW_AT_byte_size` over a declaration).
- New symptom: `loop-counter-unsigned-bls`.

## Next

- `PedIK.cpp` and `PopCycle.cpp` (the rest of #162), and `wip/Code/Peds/pedplacement.cpp`.
