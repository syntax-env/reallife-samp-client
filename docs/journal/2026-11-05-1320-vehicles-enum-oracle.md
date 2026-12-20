# Vehicles: WaterLevel, Bmx, boat, Planes and train named from their enum lists (intent wave 14)

## Done

- Named constants in `WaterLevel.cpp`, `Bmx.cpp`, `boat.cpp`, `Planes.cpp` and `train.cpp` (#1661, #1654, #1657,
  #1659), each from the enums the unit's compile unit carries in the original (the method of
  `2026-11-05-1237-script-units-enum-oracle.md`): every enum a change added to our object's DWARF is in the
  original's list for that unit. `Bmx.cpp`'s list now equals the original's.
- Unit-owned enums from the DWARF's anonymous enums: `WaterLevel.h`'s `WATERLAYER_*` and `QUADSTRIS_*` (the kind of
  an entry of the block lists, in its top two bits), `train.h`'s `TTYPE_*` (the four track files) and `CTrain`'s
  `DOORS_*`, `E*` (the steps of a stop at a station, `m_PassengersMode`) and `TGEN_*`, `Planes.h`'s `PGEN_*`.
- Shared headers: `HierarchyIds.h` has the DWARF's whole frame enum now (plane, heli, truck, boat, train, fake
  heli/plane, bike, BMX and ped groups, each restarting at its own value); `Vehicle.h` `ROT_AXIS_*` (the axis
  `SetComponentRotation` takes) and `NO_CAR_LIGHT_OVERRIDE`/`FORCE_CAR_LIGHTS_*` (`OverrideLights`); `DamageMgr.h`
  `DT_PLANE_*`.
- `WaterLevel.cpp`'s buffer tests are `Sprite.h`'s sizes: `TEMPBUFFERINDEXSIZE - 6` and `TEMPBUFFERVERTSIZE - 4`
  before a rectangle, `- 3` and `- 3` before a triangle (4090/2044, 4093/2045).

- `boat.cpp`'s autopilot mission cases are named too: case labels put no enum into the DWARF (confirmed again here,
  the `MISSION_*` enum stays out of our object's list), so the original's list can't tell whether it named them.

## Learned

- The planes' frames number from 12 (`PLANE_NULL = 11`): `m_aCarNodes[16..24]` in `Planes.cpp` are the rudder,
  elevators, ailerons, gear and the two misc frames (`PLANE_MISC_A`/`_B`, the secondary gear on some
  models), and `GetAeroplaneCompStatus` takes the same ids.
- Left for the shared headers' owners (the enum lists show them): the originals of `Planes.cpp` and `train.cpp`
  also have `STRFLAG_*` and `STRINFO_*` (`streaming.h`: ours spells the load states `STREAMING_*`),
  `UNUSED_OBJECT` (the `ObjectCreatedBy` change of #2137), `CPedGroup`'s `RANDOM_GROUP`/`MISSION_GROUP`
  (`Planes.cpp`'s `GetGroupCreatedBy() != 1`), `CG_BUMPER` (`component.h`; its use in `Planes.cpp` not traced).

## Next

- `Planes.cpp`'s Harrier nozzles (`m_aCarNodes[6]`/`[3]`) and the doors' hidden objects (`[4]`, `[5]`, `[7]`) are car
  frame ids on a plane; left as numbers. Vehicle model indices stay numbers (pending the model ID decision), as do
  `DoVehicleLights`' flags (no enum in the DWARF).
