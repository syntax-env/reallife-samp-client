# 2026-11-30: #2815 cleanup: the car alarm's states, the door flags and the on-fire health in Vehicle.h

**Done** (the cross-directory part of #2815):

- `CAR_ALARM_PENDING` (0xffff) and `CAR_ALARM_DURATION_MS` (15000) moved from Physical.cpp to `Vehicles/Vehicle.h`
  and are used where cargen.cpp arms a generated car's alarm, where TaskCarAccessories.cpp sets it off on getting
  in, in `CVehicle::ProcessCarAlarm` and in `IsAlarmActivated`.
- `CAR_DOOR_FLAG_*` moved from `Task/TaskCarUtils.h` to `Vehicles/Vehicle.h`, next to the `m_nGettingInFlags`
  they describe: `CAutomobile::ProcessAutoBusDoors` tests the same bits (1 and 4). TaskCarUtils' users get them
  through Vehicle.h, which they all already include.
- `VEHICLE_HEALTH_ON_FIRE` (250.0f) is used in script6.cpp, garages.cpp and AEVehicleAudioEntity.cpp's four tests
  (no Audio pull request was open).

All names ours, as before (the DWARF has none for these).

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects shows no
"only in ours"; `tools/format.sh --check` clean.
