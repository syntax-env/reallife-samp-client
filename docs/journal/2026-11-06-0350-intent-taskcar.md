# Intent read of TaskCar.cpp (#1635)

## Done

Read all of `src/Code/Task/TaskCar.cpp` in order. Bytes unchanged on both architectures.

- Raw values named: `CGameLogic::SK_FADEOUT`, `WEAPONSLOT_TYPE_SMG`, `CAR_DOOR_*` and `CAR_WINDSCREEN` for door numbers,
  `PEDMOVE_RUN`, `STATUS_PLAYER_DISABLED`, `TEMPACT_NONE`, `MAX_NUM_ENTITIES`, and the handling's anim group 19 as
  `ANIM_VEH_CONVERTIBLE == AnimGroup + ANIM_VEH_STD`: the columns on line 3246 fit that spelling exactly, as they do
  for `TaskCarUtils.cpp`'s coach and bus tests, so the old "no name in the DWARF" comment was wrong.
- Locals the DWARF has, which `dwcmp` listed as missing or misnamed: `pNextSubTask`, `pSubTask`, `pFirstSubTask`,
  `pReturnTask`, `p`, `taskCloseDoor`, `task`, `upsideDownCarChecker`, `nDoorFlags`, `bSetCruiseSpeed`, `distIntoCycle`,
  `pEventLeaderExitedCarAsDriver`, and non-const `nStatus` and `nSubTaskType`. Several functions went from early
  returns to the single-exit form those locals imply.
- `pTarget`, `pDriver`, `pSequence`, `iTaskType`, `pTask` and `pVehicle` are gone: the original has none of them.
- Inlines the original calls: `UsesTandemSeating`, `SetUsesCollision`, `GetPedType`, `CModelInfo::GetColModel`,
  `CVector::FromSubtract`. `TaskCar.h`'s `Clone`s write the member directly, as the original doesn't call the setter.
- Comments on the non-obvious functions, `// original bug:` on `GetCameraStickModifier`'s repeated task type.

## Learned

- A baseline `dwcmp -a --loclists --inlined --scopes --types` is the best to-do list for an intent read: it names the
  locals and inlines a draft lacks, and those rewrites compiled the same almost every time.
- `bool b = x != y;` gives a location list; the original's `const=1` with the same code is `bool b = true; if (x == y)
  b = false;`, because SimplifyCFG's select drops the second debug value (`bRhsSeat`). The same rewrite of
  `playRadioAnim` broke arm64 and left its location list different, so that one stays.

## Next

`ABORT_PRIORITY_*` are `#define`s in `Task.h`; the original has an anonymous enum in `CTask` (`Task.h:195`). Moving
them touches about 30 files, so it's a change of its own.

Left in `dwcmp`, **unconfirmed** causes: `bSwingDoor`, `iNewTargetDoor` and `playRadioAnim` (`const=0` in the original,
assigned in ours), `BASE_GETIN_ALPHA` (function scope at line 1963, after the block that seems to use it), `slot` in
the `Serialize`s, `targetHeadBop`, `active`.
