# 2026-11-30: model IDs by name, second pass (#2817)

## Done

- The literal model IDs the first pass's patterns didn't reach are `ModelIds.h` names, read site by site, in three
  pull requests stacked on `models-ids-all` (9c538d3e), split by directory: Control; Animation, Audio, Clothes,
  Core, FrontEnd, Renderer and SaveLoad; ModelInfo, Peds, Task and Vehicles. The kinds of sites: other variable names
  (`CarModel`, `ModelID`, `CarModelToUse`, `GenPlane_ModelIndex`, `TempID`, `WaveWeaponMI`, `iModeID`, a `CarMI`
  parameter's switches), model IDs assigned or returned (`ChoosePoliceCarModel`,
  `FindSpecificDriverModelForCar_ToUse`, the roadblock and taxi choices), other model-taking calls
  (`SetModelIsDeletable`, `SetModelTxdIsDeletable`, `SetMissionDoesntRequireModel`, `RequestSpecialModel`,
  `IsCarModelNeededInCurrentZone`, `CreateCarForScript`, `VehicleCheat`, `new CHeli`/`CTrailer`/`CHandObject`,
  `GenerateNewOne`, `AddWeaponModel`/`RemoveWeaponModel`, `SetEnterCarVehicleType`'s model, a camera tweak's model),
  tables (streaming's cop, medic, fireman, cab driver lists, the cheats' ped arrays, the train configurations) and
  offsets and ranges: the special characters (`MODEL_SPECIAL01`-`MODEL_SPECIAL10`), the cutscene objects
  (`MODEL_CUTOBJ01`-`MODEL_CUTOBJ20`), the clothes slots (`MODEL_CLOTHES01`...) and the vehicles.
- `MODEL_VEHICLE_FIRST` (`MODEL_LANDSTAL`) and `MODEL_VEHICLE_LAST` (`MODEL_UTILTR1`) are ours, in
  `src/Code/Core/ModelIndices.h`, marked unconfirmed: `GetModelIndex() - 400` and the cheats' vehicle loops mean the
  vehicles' range. Each of the three pull requests adds the same block (identical changes merge cleanly).
- Comments that only restated a name now in the code are gone (`case MODEL_RHINO:  // rhino`, `// MI_BUS, MI_COACH`,
  `// 427: the SWAT van ...`, `(no model ids in the DWARF)`).

## Learned

- Strict upper bounds written as `<= MODEL_..._LAST` (`i < 320` as `i <= MODEL_CUTOBJ20`, `i < 300`, `i < 394`,
  `ndx < 612`) compile to the same bytes on both builds: clang canonicalises the compare.
- `tools/cuenums.py --brief` shows no "only in ours" on the changed objects: `#define`s add no DWARF.

## Left as numbers

- Model 0 (`MODEL_NULL` in the data, the player's model in the code): `GetModelIndex() == 0`, `SetModelIndex(0)`,
  `FillVehicleWithPeds`'s `MI = 0`; `MI >= 1` validity tests.
- 630, an upper bound of the vehicle searches (`GetModelInfo(name, MODEL_VEHICLE_FIRST, 630)`, the cheat menu's
  loop, `CCarGenerator`'s `VisMod > 630`): it's `MODEL_VEG_PALMKB8`'s ID, but the code uses it as a search end.
- The 374-381 gap (`SetModelIndexNoCreate(377)` and the like) and `CAutomobile`'s `case 400:` placeholder (ours).
- `#define MI_TAXI 420` / `MI_CABBIE 438` in `PopCycle.cpp` (`#define` blocks are #2815's).
- Comments that discuss case order by value (Vehicle.cpp's and Automobile.cpp's SimplifyCFG notes, Ropes.cpp's
  source quote).

## Next

- The coordinator rebases the stack once #2868 merges.
