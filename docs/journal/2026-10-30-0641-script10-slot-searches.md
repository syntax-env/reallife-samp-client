# 2026-10-30: script10 slot searches and the command handlers compared case by case (#96)

## Done

- `wip/Code/Control/script10.cpp` now has 36 of its 39 function symbols matching (32 before). New:
  `CTheScripts::AddToSuppressedCarModelArray`, `CTheScripts::AddToVehicleModelsBlockedByScript`,
  `CScriptsForBrains::AddNewScriptBrain` and `CScriptsForBrains::CheckIfNewEntityNeedsScript`. No FAKEMATCH: each
  shape follows the DWARF locals and the line table's columns. Left: the two command handlers (9,128 against 9,020 and
  6,696 against 6,676 bytes) and the emitted `CDecisionMaker` constructor, which isn't this unit's. The unit stays in
  `wip/`; its first comment lists what's left per case.
- Headers: `CShopping::GetNumItemsInShop`/`GetItemInShop` are inline (the original has no out-of-line copies; its
  copies are at shopping.h:95/96), and `~CAnimNameDescriptor` is an empty inline destructor (no out-of-line copy in
  the original; ours made case 1877 call one).

## Learned

- The two slot searches have no `if (bFound)` after the loop: the store is one tab deep in the line table (its
  `=` column), so it's unconditional (and writes past the end when the array is full). See
  `docs/symptoms/free-slot-search-stores-without-a-found-test.md`. The `int iSlot = -1` shape that PedGroup's searches
  matched with doesn't apply: these functions' DWARF has `loop` and `bFound` only.
- `AddNewScriptBrain`: `if (ObjectActivationRange <= 0.0f) store 5.0f; else store the range;` gives the original's
  `vmovle` into s0; the `> 0.0f` form (and every reassignment form) selects into s2. The merged store has no line of
  its own (it inherits the previous statement's), the sign of two sunk stores.
- `CheckIfNewEntityNeedsScript` matched only with the DWARF's locals used as written: `while ((loop < 70) &&
  (!bFound))`, `bMatch` reset each iteration and set by the combined type/model test (both on one line, 487),
  `RandomInt`, `bFound = true` after the call. The `for` loop with `return` put the induction pointer at +0xe.
- Comparing the big handlers case by case: a throwaway script split both our object's and the original's `tbh`
  tables (`tools/switchcases.py`'s `switches()` with an `armdis.Object` shim that reads the table from the section
  data), took each target's reachable blocks reached from fewer than four targets, and diffed them with registers
  normalised. A second script compared each case's inlined subroutines (DWARF `DW_TAG_inlined_subroutine` low_pc
  mapped to the case). The inlined-subroutine diff was the quickest finder: it named `SetCanBeDamaged`,
  `SetEngineOn`, `GetIsLawEnforcer`, `GetPedType`, `CMatrix::Translate`, the shopping getters, `CQuaternion::Set`
  and the `CQuaternion(0,0,0,0)` initialiser of 1900's `temp_quat` (the zeroing `vst1` in the prologue). Worth turning
  into a tool (`tools/casediff.py`?) if more handlers come up.
- Return structure: see `docs/symptoms/script-handler-return-preset-shows-the-default.md`. Both handlers had
  empty `return 0` cases listed in the original and `return -1` for everything else; the draft had it the other way
  round.
- 1808/1830/1831/1920's target is `ScriptParams[1] >= 0 ? ped : NULL`, then `ScriptParams[2] >= 0 ?` the vehicle
  (two `if`s at col 8, lines 1486 and 1496), not "the vehicle when there's no ped".
- `if (ZoneIndex >= 0)` becomes `cmp r0, r6` with a hoisted `-1` once two cases use it; the original's `cmp #0; blt`
  is an early `if (ZoneIndex < 0) return 0;`.
- Other symptoms: `getat-null-check-kept-unless-an-inline-setter-follows.md`,
  `script-params-read-into-locals-before-an-inline.md`, `branch-results-merged-into-one-set-of-stores.md`.

## Next

- The frames: 1800's is 0x88 against 0x90 (the original's ZoneLabel is at r7-0x66, next to the guard) and 1900's
  0xd8 against 0xc8 (the draft doesn't declare the DWARF's function-scope `bool bFoundBeatInfo`, line 4165). Some
  case-scoped locals probably need their own blocks (stack colouring) or a different declaration order.
- 1855/1854's search filters (no `FindPlayerPed` call in the original; a test of the slot pointer against 0x448 and
  flag bits at +0x1d/+0x40), 1931/1944 (`CEntity::GetType`), 1963/1964 (`GetVehicleTowedByThisOne`), 1956.
- Where the return value's `movs r4, #0` lands in some cases (1828, 1904, 1995): it's in a shared tail in ours. These
  are register-allocation/tail-merge differences and probably move once the frame and the other cases agree.
