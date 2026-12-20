# 2026-10-30: script4.cpp from source (#102)

## Done

- `Code/Control/script4.cpp` moved from `wip/` to `src/`: all 15 of its functions match and `make` is identical.
  The two command handlers were what was left (`ProcessCommands800To899` the right size with one swapped pair,
  `ProcessCommands900To999` 7388 bytes against 7428). One FAKEMATCH (below). Closes chunk #102.
- `ProcessCommands900To999`, found case by case with the `casediff` script (switch-table cases diffed one by one):
  - Logic fixes: case 965 adds `GetHeightAboveRoad()` (the vtable call at slot 54), not
    `GetDistanceFromCentreOfMassToBaseOfModel()`; case 988 passes `ScriptParams[0]` to `CRadar::SetEntityBlip`, not
    the pickup index `GetActualPickupIndex` returned (the original computes it and doesn't use it; the line table's
    argument column says `ScriptParams[0]`); case 917 uses `CentreX/Y/Z`, the locals `CorrectAspect` takes by
    reference elsewhere (stack slots, so the original stores them), not `NewX/Y/Z`.
  - Shapes: the compare cases 944, 945, 970, 974, 976 and 978 set `LatestCmpFlagResult` and call
    `UpdateCompareFlag` once (see the symptom file); with them the per-case `movs r5, #0; b exit` tails the previous
    draft couldn't get came out by themselves (the "too many predecessors" theory in the old comment was wrong).
    Case 971 reads the parameters into `NewX/Y/Z` before `CTimer::Stop()`; 979 stores the heading as
    `ScriptParams[3] = *(Int32 *)&NewHeading`; 924 tests `VEHICLE_TYPE_CAR` before `VEHICLE_TYPE_BIKE`.
  - The last difference was the literal pool order of case 999's two entries: an empty `case 952: break;` (952 or
    953, unconfirmed) between 951 and 954, which SimplifyCFG drops, moving case 999 into its slot of the case list
    (existing symptom `removed-noop-cases-reorder-literal-pool.md`). Case 999 stays last in the source, as the line
    table has it (line 6161).
- `ProcessCommands800To899` case 886: the loop is `while ((NewPedType != PEDTYPE_CIVMALE) && (NewPedType !=
  PEDTYPE_CIVFEMALE) && (Tries < 5)) { ...; Tries++; }` (the type test at the `while`'s first `&&`, column 43; the
  `Tries < 5` compare on the `Tries++` line), and `Tries = 0;` comes before `NewPedType = PEDTYPE_COP;` (the DWARF
  lists `Tries` first: first DBG_VALUE order). The preheader's `mov.w r11, #6; movs r5, #0` only came out with
  `Tries` declared before `NewPedType`, against the DWARF's declaration lines (142-144): FAKEMATCH. Creating the
  `cleanup` issue was refused; its text is in the PR description.
- `PedType.h`: `CPedType::IsFemaleType` tests `PEDTYPE_PROSTITUTE` first (case 931 compares 5 first; the line
  table puts the 22 compare at the `||` column, which the first operand takes). Its only other user in the
  original is `CIdleCam::ProcessFOVZoom`.
- `tools/graft.py` keeps a string section nothing refers to when the piece has the same one byte for byte. Case 912's
  `strcat(FileName, ".txd")` is a memcpy from a constant string that the backend turns into immediate stores, so
  `.txd` is emitted but unreferenced, in the original too; graft dropped it, which shifted `.rodata` and everything
  pointing past it.

## Learned

- New symptom files: `compare-flag-calls-per-branch-tail-merge-across-cases.md`,
  `float-result-stored-as-int-param-keeps-integer-phi.md`, `loop-header-phi-order-follows-declaration-order.md`.
- funcdiff matching all 15 functions still left `make` failing (the dropped string section); a unit that moves to
  `src/` needs `make`, not just funcdiff.

## Next

- The FAKEMATCH: a source shape that gives the loop header's phis in the original's order with the DWARF's
  declaration order.
