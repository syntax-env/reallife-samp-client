# 2026-11-02: PedGroup.cpp builds from src/ (#157)

**Done:**
- `Code/Peds/PedGroup.cpp` moved to `src/` and `make` is identical. Two same-size functions go in `config/nonmatching.csv`: `CGroupEventHandler::ComputeResponseLeaderEnteredCar` and `ComputeResponseLeaderExitedCar`. These are the object's first rows.
- The globals are now defined where the compile unit's DWARF puts them:
  - the allocators at lines 714-719, just before `CPedGroupDefaultTaskAllocators::Get` (722);
  - `CPedGroups`' statics at 3768, before `AddGroup`;
  - the gang sizes before `CPedGroupPlacer::PlaceGroup`.

  This fixed `.ARM.extab`/`.ARM.exidx`. With the globals at the top of the file, `__cxx_global_array_dtor` and the `__cxx_global_var_init`s created `.text.startup`'s unwind section before `.text`'s (§4.10's row on extab order).
- `.bss` needs `ms_groups` before the allocators. That only came with a FAKEMATCH `(void)CPedGroups::ms_groups;` in the first function (cleanup #1268). Symptom: `docs/symptoms/global-first-in-bss-from-a-removed-reference.md`.

**Learned:**
- The last session's open lead was "whatever made `__cxx_global_var_init.6`". It isn't an initialiser: `.6` is `.str.6`, the second string literal "CompGreetResp" in `ComputeGreetResponse`. String literals share the module's counter. With the globals at their DWARF lines, ours numbers `ms_groups`' initialiser `.7` like the original's.
- `ComputeResponseLeaderExitedCar`, traced with `-print-after-all`: in the `||`/`&&` forms EarlyCSE merges the two AnimGroup loads. The module-level InstCombine then narrows both compares to i8 before any SimplifyCFG sees the chain, which gives the i8 range and the extra `uxtb`. Only one evaluation in the front end gives the original's i32 range: a `switch`, which the first SimplifyCFG turns into the range before InstCombine runs. The line table agrees: the `ldrb` is at the condition's start, 1932:11, and `pHandling` at 17, as `switch(` at three tabs gives. Still open: the switch form's preheader puts the hoisted CTaskSimpleNone vtables in other slots (0.904), and the original's range check is at column 71, where ours is at the `switch` keyword.
- Before `ms_groups` was moved, the DWARF's locals were compared against ours. Several matching early functions differ from them (`SetLeader`'s `currWeapon`/`modelIndex` blocks, `Process`'s `pFollower`/`f2`/`vDiff` with `CVector::FromSubtract`, the StandStill allocator's `membership`/`pGroupIntelligence`, `IsFollower`'s `b`). This is source fidelity only (same bytes) and isn't done yet: `tools/dwcmp.py` lists them.

**Next:** #1268 (which early function referenced `ms_groups`). The two nonmatching rows. The DWARF-locals cleanup above.
