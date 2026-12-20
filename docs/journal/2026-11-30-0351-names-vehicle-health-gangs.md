# 2026-11-30: #2815, our names for vehicle health and engine status, and TaskGangs' timings

## Done

- `VEHICLE_HEALTH_ON_FIRE` (`250.0f`, Vehicle.h): the health below which a vehicle burns (Automobile, Bike, boat,
  Heli, Planes, Vehicle, TaskGangs, TaskPolice; 20 uses). `ENGINE_STATUS_MAX` (250), `ENGINE_STATUS_ON_FIRE` (225)
  and `ENGINE_STATUS_FIRE_OUT` (215) in DamageMgr.h, for SetEngineStatus' clamp, the status a car's engine gets when
  its health drops into the fire range, and ExtinguishCarFire's. All ours, marked unconfirmed.
- TaskGangs: `#define`s for CTaskComplexProstituteSolicit's session timings (`SHAG_*_MS`, `SECLUDED_STOP_TIME_MS`,
  `AFTER_SEX_MOOD_TIME_MS`) and the gang leader's lean-on-a-car test (`LEAN_*`).

## Learned

- `CPad::GetCarGunUpDown`'s `fLimit` (the `2500.0f` its callers pass) isn't read by its body: not worth a name.
- Most of Task's remaining literals are timers and blend rates passed straight to a named parameter
  (`CTaskSimpleStandStill(500, ...)`, `BlendAnimation(..., 8.0f)`) or collision-sphere tables: left as they read.

## Next

- `VEHICLE_HEALTH_ON_FIRE`'s uses outside Vehicles/Task/Peds (Control's scripts and garages, AEVehicleAudioEntity)
  for the agents on those directories.
