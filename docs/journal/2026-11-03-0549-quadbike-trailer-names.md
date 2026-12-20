# 2026-11-03: QuadBike.cpp and Trailer.cpp constants from the DWARF (#340)

**Done**

- `QuadBike.cpp`: anim group 10 is `ANIM_QUAD_PED`, cheat 41 is `CCheat::BACKTOTHEFUTURE_CHEAT` (it guards
  `DoHoverSuspensionRatios`), door status 4 is `DT_DOOR_MISSING`.
- `Trailer.cpp`: statuses 10 and 11 are `STATUS_TRAILER` and `STATUS_SIMPLE_TRAILER`, car nodes 20 and 21 are
  `CAR_MISC_A` and `CAR_MISC_B`.

**Learned**

- `Entity.h` calls its status names after 2 re3's and unconfirmed, but the DWARF has the whole set:
  `STATUS_PHYSICS` = 3, `STATUS_TRAILER` = 10, `STATUS_SIMPLE_TRAILER` = 11 (`llvm-dwarfdump --name=STATUS_...`).
  Its comment could be updated once each value is checked.
- Wheel statuses have no enumerators in the DWARF (`SetWheelStatus` takes a `uint32`), and vehicle model
  indices have no `MI_` names, so those stay literals.

**Next**

- #340's other numbers (model indices 525/606/607/610, wheel status 2, the wheel ids) need invented names.
