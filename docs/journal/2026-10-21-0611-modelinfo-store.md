# Code/ModelInfo ModelInfo.cpp from source (#117, part 2)

## Done

- `ModelInfo.cpp` builds from source: the model info stores, `Initialise`, `ShutDown`, the name and hash lookups,
  `Add*Model` and the `Is*Model` tests.
- The model infos' constructors are inline in their headers (`CAtomicModelInfo`, `CDamageAtomicModelInfo`,
  `CLodAtomicModelInfo`, `CTimeInfo`, `CTimeModelInfo`, `CLodTimeModelInfo`, `CClumpModelInfo`, `CWeaponModelInfo`,
  `CPedModelInfo`): the stores' static initializer inlines them at those lines. `CVehicleModelInfo`'s is out of line.

## Learned

- `GetModelInfo`'s backward search uses its own loop variable; with the forward loop's `i` the two "found" tails merge
  (`docs/symptoms/shared-tail-sunk-same-loop-variable.md`).
- Model indices 374 to 381 (the generic car parts with `CTempColModels`' door, bumper, panel, bonnet, boot, wheel and
  two body-part col models) have no names in the DWARF; they're plain numbers for the naming issue.

## Next

- `VehicleModelInfo.cpp`: 75 functions and about 20 data tables (`carIds`, `truckIds`, ..., `ms_vehicleDescs`).
