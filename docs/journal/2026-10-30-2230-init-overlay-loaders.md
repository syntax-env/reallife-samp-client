# 2026-10-30: Init_overlay.cpp's loaders (#138)

## Done

- `wip/Code/Core/Init_overlay.cpp`: 33 of the unit's 37 functions match (30 before). New:
  - `CPopulation::LoadCarGroups`: logic fix. The original has no `bIsAGroup` (it's not in the DWARF, unlike
    `LoadPedGroups`'s). A line counts as a group when `carsingroup > 0` (`cmp r9, #1; blt` at line 5088). `fd` is
    declared where it's opened (`u_native fd = CFileMgr::OpenFile(...)`, DWARF line 5026, column 16).
  - `CAnimManager::ReadAnimAssociationDefinitions`: declaring the DWARF's unused `int32 j;` (line 4233) fixed the
    order of the two zero moves in front of the loop. The loop is `while ((pLine = CFileLoader::LoadLine(fid)) !=
    NULL)` (the call at column 18 of line 4234).
  - `CPopulation::LoadPedGroups`: `int32 end, start;` and `int32 pedgrp, i, pedsingroup;`. The DWARF only gives the
    lines, and other orders within them don't match.
- Left (the file's first comment): `CTimeCycle::Initialise`, `CTaskSimpleFight::LoadMeleeData`,
  `CPedStats::Initialise` and `CWeaponInfo::Initialise`. None of them is missing a DWARF local.

## Learned

- New symptom file: `unused-dwarf-local-reorders-loop-constants.md`. A loop's preheader constants follow the
  allocas' order, so an unused local the DWARF lists, or the order of locals declared on one line, can be what's
  left.

## Next

- `CPedStats::Initialise`: the original's induction offset starts at the last field (0x32), and its stores aren't
  paired into `strd`s. That's loop-strength-reduction territory.
