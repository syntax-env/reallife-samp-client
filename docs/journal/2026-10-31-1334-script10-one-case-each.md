# script10.cpp: both command handlers one case from matching (#96)

## Done

- **`wip/Code/Control/script10.cpp`:** `ProcessCommands1900To1999` went from 13 differing cases to one (1958), and
  `ProcessCommands1800To1899` from two to one (1891), per `tools/casediff.py`:
  - 1931/1944 switch on `GetType()` (cases vehicle, ped, object; the original compares 4, 3, 2), not if/else-if on
    `GetIsType*`.
  - 1956 follows the DWARF: `iPedID`, `iStage`, `pTask = GetTaskPrimary()`, `pTaskSequence`'s progress read without
    a type test, `const CTask *pSubTask = GetSubTask()` tested for a use-sequence task. 1957 gets `iOtherPedID`,
    `iTime` and `pSecondPed`.
  - 1963/1964 nest their tests (`if (pTrailer) { if (pVehicle) ... else ... } else
    ...GetVehicleTowedByThisOne()`); 1964 calls `BreakTowLink` in both arms, merged at line 0.
  - 1969 uses the function-scope `bool bFoundBeatInfo = false` (location list const 0, then 1) with one shared `-1`
    block after the chain; the zero-offset branch's `ABS` test is nested in an `else` (line 5803 is one level deeper).
  - 1906 passes `bPlayTiredAnim = true` (the DWARF's const 1 on the inlined constructor; the draft had false) and reads
    `ScriptParams[2]`/`[3]` before the pool lookup; 1920's three stores follow lines 4638–4640.
  - 1854's model filter was a logic bug: `(model == ScriptParams[4] || ScriptParams[4] < 0) && CanBeDeleted()`
    (`docs/symptoms/call-reached-from-both-arms-of-an-or.md`).

## Learned

- **1958's last difference is the merge block's phi order:** the tag position's x, y, z come out of the if/else as
  phis in x, y, z order and become `ldm`/`stm`; IR surgery that only reorders them to z, x, y gives the original's
  `ldrd`/`ldr` and `strd`/`str`. No source spelling tried (per-field stores, stores in each arm, `NewX`.., whole
  `CVector` copies, `Int32` reinterprets) changes the order; `TempCoors` is promoted after inlining, outside what
  `tools/m2rorder.py` models.
- **1891** (`GetAt` then `GetIndex` of the same vehicle): the original loads the pool pointer, then the handle, then
  hoists `m_aFlags` above the `index >= 0` test (`cmp #0; blt`) and reuses it in the sunk `GetIndex`. Ours tests
  first (`cmp #-1; ble`) and reloads. Moving GetIndex into the if, `== true`, locals for the handle or the index: no
  change.

## Next

- 1958 and 1891 would each make their handler match: find what gives SROA's (or GVN's) z, x, y phi order, and what
  hoists 1891's flags load (GVN load PRE into the entry block?).
