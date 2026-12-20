# 2026-10-23: Code/Vehicles Heli in wip (#188)

**Done**

- `wip/Code/Vehicles/Heli.cpp`: 34 of the 36 functions written match; `ProcessControl` and `SearchLightCone` aren't
  written yet (the file's first comment). `Heli.h` has the class with its virtuals and statics.
- Header additions it needed: `CTaskComplexSequence` (`TaskBasic.h`), `CTaskComplexUseSwatRope`
  (`TaskEmergencyServices.h`), `CDarkel::RegisterCarBlownUpByPlayer`, `CCarCtrl::NumAmbulancesOnDuty` and
  `NumFireTrucksOnDuty`, `CShadows::StoreShadowForVehicle` with `VEH_SHD_TYPE`, `gVehicleDistanceFromCamera`,
  `GetCurrentAtomicObjectCB` (`Automobile.h`) and RenderWare's `RpAtomicSetFlags`.
- `CDoor::Init` sets the axis before the direction (`door.h`), as the Hunter's inlined copy in the `CHeli`
  constructor stores them.

**Learned**

- Four new symptoms in `docs/symptoms/`: `clamp-tests-high-then-low-then-reselects`, `model-index-load-width`,
  `float-constant-off-by-one-ulp` and `switch-table-in-constant-island`.
- The DWARF's order of inlined calls isn't call order: `ProcessControlInputs` sets the handbrake, brake, steer and
  gas (`SetBrakePedal(1.0f)`; the brake pedal is the heli's last input), which only matched after reading the stored
  offsets.
- `IsSandStorm(short)` is the inline the DWARF calls `_Z11IsSandStorms`: the `s` is its parameter.

**Next**

- Heli's `ProcessControl` and `SearchLightCone`, then `UpdateHelis` and `PreRender`.
