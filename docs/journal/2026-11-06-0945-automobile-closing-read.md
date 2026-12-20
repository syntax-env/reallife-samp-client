# Automobile.cpp: the closing read, PreRender to the end (#1652)

## Done

- Read every function from `PreRender` to `IsInAir` (the earlier passes read the top of the file through
  `UpdateWheelMatrix`), so the whole unit has had its intent read; #1652 closes.
- `tools/cuenums.py`: enums 72/72 (`RemoveUpgrade(VEH_UPGRADE_NITRO)` in `NitrousControl`), constants 68/69
  (`SAND_WHEEL_BOGDOWN_LIMIT` is the 0.3 speed limit in `DoSoftGroundResistance`'s bogged-down test, inferred from its
  value and meaning). `HYDRAULIC_CRAWL_LENGTH_MULT` (0.7) has no literal in the hydraulics code to name.
- `tools/dwcmp.py`: `PreRender`'s extra `CVector` constructor was `aWheelOffsets` (the difference stored in it on its
  own line, then `GetSpeed(aWheelOffsets[i])`); location lists fixed by initialisers (`fOutsideVector = 1.0f`,
  `fRotSpeed = 0.0f`, `nNoOfCollisions = 0`, `bSteeringWheels = false`, `ppAtomicData = &pCurrentAtomic`,
  `pEntity`), and `CMaths::Clamp`'s `const float val` (only Automobile.cpp calls it).
- Names (`AUDIO_EVENT_WEAPON_FIRE`, `FX_PLAYING`/`FX_STOPPED`, `VEHICLE_ATOMIC_DAMAGED`, wheel indices) and comments
  (wheel-particle flags, the nitro state in `m_fTyreTemp`, tyre heat, the heli dust prims, the rhino's extra wheels).

## Learned

- **A one-armed `if` whose assignment SimplifyCFG speculates into a select keeps only the assignment's debug value.**
  `uint32 x = CAR_CHASSIS; if (model == 544) x = CAR_MISC_B;` gives `x` a `DW_AT_const_value` of 21 (the assigned
  value), not a location list: the original's `const=21` named which value is assigned in the `if`. Writing it the
  other way round (`= CAR_MISC_B; if (!= 544) = CAR_CHASSIS`) gives `const=1`, a ternary no value at all.
- **A first `=c` in a location list that the code never uses is an initialiser both branches overwrite**
  (`float fOutsideVector = 1.0f;` before an if/else that sets it, `float fRotSpeed = 0.0f;`).
- **An extra inlined constructor in `operator-` (dwcmp `calls-extra`) can be a missing local:** the original stored the
  difference in a local array the DWARF lists (`aWheelOffsets`), so its result is copied, not constructed, at the call.

## Left (explained in the PR, not fixed)

`bDoFrontSkidSmoke`'s `=0 =1` (the other shapes change the code), `Red1`..`Blue2`'s listing order (uninitialised
declarations give the order but change the code or the location lists), `nLoops`, `GetTowBarPos`'s offsets,
`fAngX`, `RcbanditCheck1CarWheels`'s `pModelInfo`, the sector loops' listing order, inlined `this` locations.
